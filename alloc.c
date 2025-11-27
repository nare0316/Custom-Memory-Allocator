#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#define PAGE_SIZE 4096
#define FPGA_SIZE (1 << 30)
#define BLOCK_COUNT ((1 << 30) / (1 << 12))
#define HEADER_MEM 2  //1 byte for free flag, the rest for the number of consecutive blocks

void startup(void) __attribute__((constructor));

void *base;
void *Brk;
int fd;

//this function run before exit
void cleanup() {
    munmap(base, FPGA_SIZE);
    close(fd);
}

//this function run before main
void startup(void) {
    if (HEADER_MEM <= 0) {
        perror("Invalid argument for HEADER_MEM parameter");
        exit(-1);
    }
    fd = open("/sys/bus/pci/devices/0000:00:01.0/0000:01:00.0/resource0", O_RDWR);
    if (fd < 0) {
        perror("open failed");
        exit(-1);
    }
    base = mmap(NULL, FPGA_SIZE, PROT_NONE, MAP_SHARED, fd, 0);
    if (base == (void*)-1) {
        perror("mmap failed");
        exit(-1);
    }
    Brk = base;
    atexit(cleanup);
}

int set_permision(void *addr, size_t size) {
    int t = mprotect(addr, size, PROT_WRITE | PROT_READ);
    if (t < 0) {
        perror("mprotect failed");
        return -1;
    }
}

int unset_permision(void *addr) {
    int t = mprotect(addr, *((char *)addr + 1) * PAGE_SIZE, PROT_READ);
    if (t < 0) {
        perror("mprotect failed");
        return -1;
    }
}

void merge_adjacent() {
    char *cur_ptr = base;
    while (cur_ptr < (char *)Brk) {
        if (*(cur_ptr) == 0) {
            char *frame_addr = cur_ptr;
            size_t free_blocks_count = 0;
            while ((cur_ptr < (char *)Brk) && (*(cur_ptr) == 0)) {
                free_blocks_count += *(cur_ptr + 1);
                cur_ptr += *(cur_ptr + 1) * PAGE_SIZE;
            }
            set_permision(frame_addr, HEADER_MEM);
            *(frame_addr + 1) = free_blocks_count;
            unset_permision(frame_addr);
        } else {
            cur_ptr += (*(cur_ptr + 1) * PAGE_SIZE);
        }
    }   
}

void print_frame_headers() {
    char *cur_ptr = base;
    printf("**************Frames Table************\n");
    while (cur_ptr != Brk) {
        printf("addr: %p\nfree: %d\nblock_count: %d\n", cur_ptr + 2, *cur_ptr, *(cur_ptr + 1));
        cur_ptr += (*(cur_ptr + 1) * PAGE_SIZE);
        printf("............\n");
    }
}
void *c_malloc(size_t size) {
    if (size <= 0) {
        perror("Invalid malloc argument");
        return NULL;
    }
    size += HEADER_MEM;
    size_t block_count = ((size % PAGE_SIZE) == 0) ? size / PAGE_SIZE : size / PAGE_SIZE + 1;

    //if there is free frame
    char *cur = (char *)base;
    while (cur != Brk) {
        //if there is a free frame there exactly the size of the block count
        if (*(cur + 1) == block_count && *cur == 0) {
            set_permision(cur, block_count * PAGE_SIZE);
            *cur = 1;
            return cur + HEADER_MEM;
        } 
        //if there is a free frame there greater then the size of the block count
        if (*(cur + 1) > block_count && *cur == 0) {
            *(cur + *(cur+1) * PAGE_SIZE) = 0;
            *(cur + *(cur+1) * PAGE_SIZE + 1) =  *(cur+1) - block_count;
            set_permision(cur, block_count * PAGE_SIZE);
            *(cur + 1) = block_count;
            *cur = 1;
            return cur + HEADER_MEM;
        }
        cur += (*(cur + 1) * PAGE_SIZE);
    }
    //if there is no free frame
   
    set_permision(Brk, block_count * PAGE_SIZE);
    *((char *)Brk) = 1;
    *((char *)(Brk) + 1) = block_count;
    void *addr = Brk + HEADER_MEM;
    if (Brk +  (block_count * PAGE_SIZE) > base + (1 << 30)) {
        perror("Not enougth memory");
        return NULL;
    }
    Brk += (block_count * PAGE_SIZE);
    return addr;
}

void c_free(void *ptr) {
    if (ptr == NULL || ptr >= Brk) {
        return;
    }
    ptr = (char *)ptr - HEADER_MEM;
    if (*((char*)ptr) != 1) {
        raise(SIGSEGV);
    }
    //just minus Brk if the given frame is at the top of memory
    if ( ((char *)ptr + *((char *)ptr + 1) * PAGE_SIZE ) == Brk) {
        unset_permision(ptr);
        Brk -= (*((char *)ptr + 1) * PAGE_SIZE);
        return;
    }

    *((char *)ptr) = 0; 

    //unset permition
    unset_permision(ptr);
    //merge_adjacent
    merge_adjacent();
}


void *c_realloc(void *ptr, size_t size) {
    if (ptr == NULL) {
        return NULL;
    }
    size += HEADER_MEM;
    ptr = (char*)ptr - HEADER_MEM;
    if (*((char *)ptr) == 0 || (char *)ptr + HEADER_MEM >= (char *)Brk) {
        perror("Invalid realloc argument");
        return NULL;
    } 
    if (size == 0) {
        return ptr;
    }
    
    size_t block_count = ((size % PAGE_SIZE) == 0) ? size / PAGE_SIZE : size / PAGE_SIZE + 1;
    if ( *((char *)ptr + 1) == block_count) {
        return (char *)ptr + HEADER_MEM;
    } 
    //shrinking in place
    if ( *((char *)ptr + 1) > block_count) {
        int free_blocks_count =  *((char *)ptr + 1) - block_count;
        *((char *)ptr + block_count * PAGE_SIZE) = 0;
        *((char *)ptr + block_count * PAGE_SIZE + 1) =  free_blocks_count;
        unset_permision(ptr + block_count * PAGE_SIZE);
        *((char *)ptr + 1) = block_count;
        return (char *)ptr + HEADER_MEM;
    } 
    //growing in place
    if ( *( (char *)ptr + *((char *)ptr + 1) * PAGE_SIZE ) == 0  &&
        ( *((char *)ptr + 1) + *((char *)ptr + *((char *)ptr + 1) * PAGE_SIZE + 1) >= block_count ) ){
            int free_blocks_count = *((char *)ptr + 1) + *((char *)ptr + *((char *)ptr + 1) * PAGE_SIZE + 1) - block_count;
            set_permision(ptr, block_count * PAGE_SIZE);
            if (free_blocks_count > 0) {
                *((char *)ptr + block_count*PAGE_SIZE) = 0;
                *((char *)ptr + block_count*PAGE_SIZE + 1) = free_blocks_count;
                unset_permision((char *)ptr + block_count*PAGE_SIZE);
            }
             *((char *)ptr + 1) = block_count;
            return (char *)ptr + HEADER_MEM;
    }

    //search new free place
    void *new_ptr = c_malloc(size - HEADER_MEM);
    memcpy(new_ptr, (char *)ptr + HEADER_MEM , *((char *)ptr + 1) * PAGE_SIZE);
    c_free((char *)ptr + HEADER_MEM);
    return new_ptr;
}

void *c_calloc(size_t count, size_t size) {
    if (count == 0 || size == 0) {
        perror("Invalid calloc argument");
        return NULL;
    }    
    size_t total_size = count * size;
    void *ptr = c_malloc(total_size);
    if (ptr == NULL) {
        return NULL;
    }
    memset(ptr, 0, total_size);
    return ptr;
}

