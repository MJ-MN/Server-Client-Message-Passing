#include <stdlib.h>
#include <string.h>

#include "utils.h"
#include "queue.h"

void queue_init(queue_t *q) {
    q->head = NULL;
    q->tail = NULL;
    q->push = push_impl;
    q->pop = pop_impl;
    q->front = front_impl;
    q->empty = empty_impl;
    q->destroy = destroy_impl;
    q->free_element = free_element_impl;
}

void push_impl(queue_t *q, void *data) {
    node_t *node = malloc(sizeof(node_t));
    node->data = data;
    node->next = NULL;
    if (q->head == NULL) {
        q->head = node;
        q->tail = node;
    } else {
        q->tail->next = node;
        q->tail = q->tail->next;
    }
}

void pop_impl(queue_t *q) {
    if (q->head == q->tail) {
        free(q->head->data);
        free(q->head);
        q->head = NULL;
        q->tail = NULL;
    } else {
        void *node = q->head;
        free(q->head->data);
        q->head = q->head->next;
        free(node);
    }
}

void *front_impl(queue_t *q) {
    return q->head->data;
}

int empty_impl(queue_t *q) {
    if (q->head == NULL) {
        return 1;
    }
    return 0;
}

void destroy_impl(queue_t *q) {
    while (q->head != NULL) {
        node_t *node = q->head;
        q->head = q->head->next;
        q->free_element(node->data);
        q->pop(q);
    }
}

void free_element_impl(void *data) {
    if (data != NULL) {
        request_t *req = (request_t *)data;
        free(req->req_str);
    }
}
