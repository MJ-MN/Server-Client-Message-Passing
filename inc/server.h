#pragma once

#define MAX_LEN_OF_QUEUE 8
#define MAX_NUM_OF_EVENTS 8

typedef struct server_struct {
    client_t **client_list;
    queue_t *queue;
    int server_fd;
    int client_fd;
} server_struct_t;

int setup_server(int port);
int create_tcp_socket();
void bind_tcp_port(int server_fd, int port);
void listen_port(int server_fd);
void *process_requests(void *arg);
void *process_stdin_fd(void *arg);
void process_server_fd(server_struct_t *server_struct);
int accept_client(server_struct_t *server_struct);
void add_new_client(server_struct_t *server_struct, int client_fd);
void *process_client_fd(void *arg);
void process_msg(server_struct_t *server_c_struct, const char *rbuf, int rlen);
void process_request(request_t *req);
void process_ls_req(const char *rbuf, int fd);
void process_pwd_req(int fd);
void process_cat_req(const char *rbuf, int fd);
void send_packet(int status, int fd);
void remove_client(server_struct_t *server_c_struct);
void remove_node(server_struct_t *server_c_struct);
void free_mem(server_struct_t *server_struct);
void process_stdin(char *buf, int len, server_struct_t *server_struct);
