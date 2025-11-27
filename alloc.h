void *c_malloc(size_t);
void *c_realloc(void *, size_t);
void c_free(void *);
void *c_calloc(size_t count, size_t size);
void print_frame_headers();
void cleanup();
void startup(void);
#define PAGE_SIZE 4096