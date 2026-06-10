#pragma once

#define MAX_SIZE_OF_QUEUE 8

typedef struct request {
    int fd;
    char req_str[MAX_SIZE_OF_BUF];
} request_t;

typedef struct queue {
    int r_index;
    int w_index;
    request_t request[MAX_SIZE_OF_QUEUE];

    void (*push)(struct queue *q, request_t *req);
    void (*pop)(struct queue *q);
    request_t *(*front)(struct queue *q);
    int (*empty)(struct queue *q);
} queue_t;

void queue_init(queue_t *q);
void push_impl(queue_t *q, request_t *req);
void pop_impl(queue_t *q);
request_t *front_impl(queue_t *q);
int empty_impl(queue_t *q);
