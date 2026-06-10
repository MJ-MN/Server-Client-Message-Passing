#pragma once

typedef struct request {
    int fd;
    char *req_str;
} request_t;

typedef struct node {
    void *data;
    struct node *next;
} node_t;

typedef struct queue {
    node_t *head;
    node_t *tail;

    void (*push)(struct queue *q, void *data);
    void (*pop)(struct queue *q);
    void *(*front)(struct queue *q);
    int (*empty)(struct queue *q);
    void (*destroy)(struct queue *q);
    void (*free_element)(void *data);
} queue_t;

void queue_init(queue_t *q);
void push_impl(queue_t *q, void *data);
void pop_impl(queue_t *q);
void *front_impl(queue_t *q);
int empty_impl(queue_t *q);
void destroy_impl(queue_t *q);
void free_element_impl(void *data);
