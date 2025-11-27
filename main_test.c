#include <stdio.h>
#include <assert.h>
#include "alloc.h"


void test_malloc() {
    //malloc with invalid argument
    char *ptr = c_malloc(0);
    assert(ptr == NULL);

    //malloc with valid argument
    ptr = c_malloc(25);
    assert(ptr != NULL);

    // memory alligment
    char *ptr2 = c_malloc(1024);
    if ( ( (ptr2 - ptr) % PAGE_SIZE) == 0) {
        printf("Memory is aligned\n");
    } else {
        printf("Memory is not aligned\n");
    }
    //malloc with very large size
    ptr = c_malloc(1 << 30);
    assert(ptr == NULL);
}

void test_realloc() {
    cleanup();
    startup();
    //realloc with invalid arguments
    char *ptr = c_malloc(10);
    c_free(ptr);
    ptr = c_realloc(ptr, 5000);
    assert(ptr == NULL);
    //when  size is 0
    char *ptr2 = c_malloc(2*4090);
    char *ptr0 = c_realloc(ptr2, 0);
    assert(ptr0 == ptr2);

    //realloc with shrinking  and growing size in place 
    char *ptr3 = c_malloc(2*4090);
    ptr3[0] = 78;
    char *ptr4 = c_realloc(ptr3, 4000);
    c_free(ptr2);
    ptr = c_malloc(10);
    ptr[0] = 81;
    char *ptr5 = c_realloc(ptr, 4096);
    if (ptr3 == ptr4 && ptr5 == ptr && ptr3[0] == ptr4[0] && ptr[0] == ptr5[0]) {
        printf("Realloc with shrinking  and growing size in place  is passed\n");
    } else {
        printf("Realloc with shrinking  and growing size in place  is failed\n");
    }

    ptr[0] = 100;
    char *ptr7 = c_realloc(ptr, 4*4090);
    if (ptr != ptr7 && ptr[0] == ptr7[0]) {
        printf("Realloc with new place  is passed\n");
    } else {
        printf("Realloc with new place  is failed\n");
    }
}

void test_calloc() {
    cleanup();
    startup();
    //test clean memory
    char *ptr = c_calloc(100000, 1);
    for (int i = 0; i < 10; ++i) {
        if (ptr[i] != 0) {
            printf("Calloc clean memory test is failed\n");
            return;
        }
    }
    printf("Calloc clean memory test is passed\n");
    //invalid arguments
    ptr = c_calloc(100000, 0);
    assert(ptr == NULL);
}

void test_free() {
    cleanup();
    startup();
    char *ptr = c_malloc(1000);
    char *ptr2 = c_malloc(1000);
    c_free(ptr);
    char *ptr1 = c_realloc(ptr, 2000);
    //test for segmentation fault
    if (ptr1 == NULL) {
        printf("The segmentation fault test it passed.\n");
    } else {
        printf("The segmentation fault test it failed.\n");
    }
    //Test for reusing freed memory 
    char *ptr3 = c_malloc(1000);
    if (ptr3 == ptr) {
        printf("Test for reusing freed memory is passed.\n");
    } else {
        printf("Test for reusing freed memory is failed.\n");
    }

    //test for free invalid argument
    c_free(NULL);
    c_free(ptr3);
    //c_free(ptr3);
    
}
int main() {
    printf("\n********Test for malloc********\n");
    test_malloc();
    printf("\n********Test for realloc********\n");
    test_realloc();
    printf("\n********Test for calloc********\n");
    test_calloc();
    printf("\n********Test for free********\n");
    test_free();

    printf("\n********Memory before cleanup********\n");
    print_frame_headers();
    cleanup();
    startup();
    printf("\n********Memory after cleanup********\n");
    print_frame_headers();

}


