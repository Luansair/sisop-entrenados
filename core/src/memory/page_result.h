#ifndef PAGE_RESULT_H
#define PAGE_RESULT_H

// Indicates the result of a page table lookup operation.
typedef enum t_page_result {
    PAGE_OK,
    PAGE_FAULT,
    PAGE_ERROR
} t_page_result;

#endif // PAGE_RESULT_H