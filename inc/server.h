#pragma once

#define MAX_LEN_OF_QUEUE 8
#define MAX_NUM_OF_EVENTS 8

int setup_server(const char *sock_path);
int create_unix_socket();
void bind_socket(int server_fd, const char *sock_path);
void listen_socket(int server_fd);
void monitor_events(queue_t *queue, client_t **c_list, int server_fd, int epoll_fd,
                    struct epoll_event *events);
void process_ready_events(struct epoll_event *events, queue_t *queue,
                          client_t **c_list, int server_fd, int epoll_fd);
void process_server_fd(client_t **c_list, int server_fd, int epoll_fd);
int process_new_client(client_t **c_list, int client_fd, int epoll_fd);
void add_new_client(client_t **c_list, int client_fd);
void process_client_fd(queue_t *queue, client_t **c_list, int fd);
client_t *find_client_by_fd(client_t *c_list, int client_fd);
int process_buf(queue_t *queue, client_t **c_list, int fd,
                const char *rbuf, int rlen);
void process_request(request_t *req);
void process_ls_req(const char *rbuf, int fd);
void process_pwd_req(int fd);
void process_cat_req(const char *rbuf, int fd);
void send_packet(int status, int fd);
void remove_client(client_t **c_list, int fd);
void remove_node(client_t **list, int fd);
void process_requests(queue_t *queue);
void free_mem(client_t **c_list);
void process_stdin(char *buf, int len, int fd,
                   int epoll_fd, client_t **c_list);
