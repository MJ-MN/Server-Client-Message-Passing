#pragma once

#define MAX_NUM_OF_EVENTS 4

int setup_client(const char *sock_path);
int create_unix_socket();
void connect_to_server(int server_fd, const char *sock_path);
void monitor_events(client_t *client, int epoll_fd,
                    struct epoll_event *events);
void process_ready_events(struct epoll_event *event, client_t *client, 
                          int epoll_fd);
void process_server_fd(client_t *client);
int process_buf(client_t *client, const char *rbuf, int rlen);
void remove_server(client_t *client);
void process_stdin(char *rbuf, int rlen, client_t *client, int epoll_fd);
void print_man();
int req_ls(const char *rbuf, int rlen, char *tbuf);
int req_pwd(const char *rbuf, int rlen, char *tbuf);
int req_cat(const char *rbuf, int rlen, char *tbuf);
