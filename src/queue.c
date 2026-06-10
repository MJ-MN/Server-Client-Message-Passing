#include <stdlib.h>
#include <string.h>

#include "utils.h"
#include "queue.h"

void queue_init(queue_t *q) {
    q->r_index = 0;
    q->w_index = 0;
    q->push = push_impl;
    q->pop = pop_impl;
    q->front = front_impl;
    q->empty = empty_impl;
}

void push_impl(queue_t *q, request_t *req) {
    if ((q->w_index == q->r_index - 1) ||
        (q->w_index + 1 == q->r_index + MAX_SIZE_OF_QUEUE)) {
        return;
    }
    q->request[q->w_index] = *req;
    ++q->w_index;
    if (q->w_index >= MAX_SIZE_OF_QUEUE) {
        q->w_index = 0;
    }
}

void pop_impl(queue_t *q) {
    if (q->w_index == q->r_index) {
        return;
    }
    ++q->r_index;
    if (q->r_index >= MAX_SIZE_OF_QUEUE) {
        q->r_index = 0;
    }
}

request_t *front_impl(queue_t *q) {
    if (q->w_index == q->r_index) {
        return NULL;
    }
    return &q->request[q->r_index];
}

int empty_impl(queue_t *q) {
    if (q->w_index == q->r_index) {
        return 1;
    }
    return 0;
}
