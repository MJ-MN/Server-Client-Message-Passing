#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "log.h"
#include "utils.h"
#include "queue.h"
#include "server.h"

pthread_mutex_t client_list_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;

static char term_buf[MAX_SIZE_OF_BUF] = {0};

int main(int argc, const char *argv[]) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    if (argc < 2) {
        len = sprintf(log, "Usage: ./bin/server.out <port>\n");
        print_error(log, len); 
        close_endpoint(EXIT_FAILURE);
    }
    int port = atoi(argv[1]);
    int server_fd = setup_server(port);
    client_t *client_list = NULL;
    queue_t queue;
    queue_init(&queue);
    server_struct_t server_struct = {
        .client_list = &client_list,
        .queue = &queue,
        .server_fd = server_fd,
        .client_fd = -1
    };
    pthread_t worker_thread;
    pthread_create(&worker_thread, NULL, process_requests, &queue);
    pthread_detach(worker_thread);
    pthread_t stdin_thread;
    pthread_create(&stdin_thread, NULL, process_stdin_fd, &server_struct);
    pthread_detach(stdin_thread);
    len = sprintf(log, "Server is running...\n");
    print_log(log, len);
    write(STDOUT_FILENO, "<< ", 3);
    while (1) {
        process_server_fd(&server_struct);
        write(STDOUT_FILENO, "<< ", 3);
    }
    pthread_mutex_lock(&queue_mutex);
    queue.destroy(&queue);
    pthread_mutex_unlock(&queue_mutex);
    free_mem(&server_struct);
    close(server_fd);
    close_endpoint(EXIT_SUCCESS);
}

int setup_server(int port) {
    int server_fd = create_tcp_socket();
    bind_tcp_port(server_fd, port);
    listen_port(server_fd);
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Server created successfully!\n");
    print_success(log, len);
    return server_fd;
}

int create_tcp_socket() {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Creating TCP socket...\n");
    print_log(log, len);
    int server_fd = socket(AF_INET, SOCK_STREAM, PF_UNSPEC);
    if (server_fd < 0) {
        len = sprintf(log, "Socket creation failed!\n");
        print_error(log, len);
        close_endpoint(EXIT_FAILURE);
    }
    int enable = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));
    return server_fd;
}

void bind_tcp_port(int server_fd, int port) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Binding to port %d...\n", port);
    print_log(log, len);
    struct sockaddr_in socket_addr = {0};
    socket_addr.sin_family = AF_INET;
    socket_addr.sin_addr.s_addr = INADDR_ANY;
    socket_addr.sin_port = htons(port);
    if (bind(server_fd, (struct sockaddr *)&socket_addr,
             sizeof(struct sockaddr)) < 0) {
        len = sprintf(log, "Port binding failed!\n");
        print_error(log, len);
        close(server_fd);
        close_endpoint(EXIT_FAILURE);
    }
}

void listen_port(int server_fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Preparing to listen to port...\n");
    print_log(log, len);
    if (listen(server_fd, MAX_LEN_OF_QUEUE) < 0) {
        len = sprintf(log, "Port listening failed!\n");
        print_error(log, len);
        close(server_fd);
        close_endpoint(EXIT_FAILURE);
    }
}

void *process_requests(void *arg) {
    queue_t *queue = (queue_t *)arg;
    request_t *request = NULL;
    while (1) {
        pthread_mutex_lock(&queue_mutex);
        while (!queue->empty(queue)) {
            request = queue->front(queue);
            process_request(request);
            queue->free_element(request);
            queue->pop(queue);
        }
        pthread_mutex_unlock(&queue_mutex);
    }
    return NULL;
}

void *process_stdin_fd(void *arg) {
    server_struct_t *server_struct = (server_struct_t *)arg;
    char ch;
    int rlen = 0;
    while (1) {
        read(STDIN_FILENO, &ch, 1);
        if (ch == DEL_CHAR) {
            rlen = (rlen > 0) ? rlen - 1 : 0;
        } else if (ch == '\n') {
            term_buf[rlen++] = ch;
            term_buf[rlen] = '\0';
            process_stdin(term_buf, rlen, server_struct);
            rlen = 0;
        } else {
            term_buf[rlen++] = ch;
        }
    }
    return NULL;
}

void process_server_fd(server_struct_t *server_struct) {
    int client_fd = accept_client(server_struct);
    server_struct_t *server_c_struct = malloc(sizeof(server_struct_t));
    pthread_mutex_lock(&client_list_mutex);
    server_c_struct->client_list = server_struct->client_list;
    pthread_mutex_unlock(&client_list_mutex);
    server_c_struct->queue = server_struct->queue;
    server_c_struct->client_fd = client_fd;
    pthread_t tid;
    pthread_create(&tid, NULL, process_client_fd, server_c_struct);
    pthread_detach(tid);
}

int accept_client(server_struct_t *server_struct) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    struct sockaddr_in socket_addr;
    socklen_t socket_len = sizeof(struct sockaddr);
    int client_fd = accept(server_struct->server_fd,
                           (struct sockaddr *)&socket_addr, &socket_len);
    if (client_fd < 0) {
        len = sprintf(log, "Accepting client failed!\n");
        print_error(log, len);
    }
    len = sprintf(log, "New client was connected fd: %d!\n", client_fd);
    print_info(log, len);
    add_new_client(server_struct, client_fd);
    return client_fd;
}

void add_new_client(server_struct_t *server_struct, int client_fd) {
    client_t *new_client = malloc(sizeof(client_t));
    memset(new_client, 0, sizeof(client_t));
    new_client->fd = client_fd;
    pthread_mutex_lock(&client_list_mutex);
    new_client->next = *server_struct->client_list;
    *server_struct->client_list = new_client;
    pthread_mutex_unlock(&client_list_mutex);
}

void *process_client_fd(void *arg) {
    server_struct_t *server_c_struct = (server_struct_t *)arg;
    char buf[MAX_SIZE_OF_BUF];
    int len = 0;
    while (1) {
        len = receive_buf(buf, server_c_struct->client_fd);
        if (len == 0) {
            remove_client(server_c_struct);
            write(STDOUT_FILENO, "<< ", 3);
            break;
        } else if (len > 0) {
            buf[len] = '\0';
            process_msg(server_c_struct, buf, len);
            write(STDOUT_FILENO, "<< ", 3);
        }
    }
    free(server_c_struct);
    return NULL;
}

void process_msg(server_struct_t *server_c_struct, const char *rbuf, int rlen) {
    static __thread char packet_buf[MAX_SIZE_OF_BUF] = {0};
    static __thread int rlen_index = 0;
    memcpy(&packet_buf[rlen_index], rbuf, rlen);
    rlen_index += rlen;
    int packet_len = (unsigned char)packet_buf[1];
    packet_len = (packet_len << 8) + (unsigned char)packet_buf[0];
    if (packet_len == rlen_index) {
        packet_buf[packet_len] = '\0';
        request_t *request = malloc(sizeof(request_t));
        request->req_str = malloc(packet_len);
        memcpy(request->req_str, packet_buf, packet_len);
        request->fd = server_c_struct->client_fd;
        pthread_mutex_lock(&queue_mutex);
        server_c_struct->queue->push(server_c_struct->queue, request);
        pthread_mutex_unlock(&queue_mutex);
        rlen_index = 0;
    }
}

void process_request(request_t *req) {
    int req_type = ((int)req->req_str[3] << 8) + req->req_str[2];
    if (req_type == REQ_TYPE_LS) {
        process_ls_req(&req->req_str[REQ_LEN_SIZE + REQ_TYPE_SIZE], req->fd);
    } else if (req_type == REQ_TYPE_PWD) {
        process_pwd_req(req->fd);
    } else if (req_type == REQ_TYPE_CAT) {
        process_cat_req(&req->req_str[REQ_LEN_SIZE + REQ_TYPE_SIZE], req->fd);
    } else {
        char tbuf[MAX_SIZE_OF_BUF];
        int tlen = sprintf(&tbuf[RESP_LEN_SIZE], "Invalid request!");
        tbuf[0] = tlen & 0xff;
        tbuf[1] = (tlen >> 8) & 0xff;
        send_buf(tbuf, tlen + RESP_LEN_SIZE, req->fd);
    }
}

void process_ls_req(const char *rbuf, int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = 0;
    int ls_pipe[2];
    if (pipe(ls_pipe) < 0) {
        len = sprintf(log, "pipe ls error!\n");
        print_error(log, len);
        return;
    }
    pid_t ls_pid = fork();
    if (ls_pid < 0) {
        len = sprintf(log, "fork ls error!\n");
        print_error(log, len);
        return;
    } else if (ls_pid == 0) {
        close(ls_pipe[0]);
        dup2(ls_pipe[1], STDOUT_FILENO);
        close(ls_pipe[1]);
        execlp("ls", "ls", "--file-type", &rbuf[REQ_ARG_SIZE], NULL);
        len = sprintf(log, "execlp ls error!\n");
        print_error(log, len);
        exit(EXIT_FAILURE);
    } else {
        close(ls_pipe[1]);
        int status = 0;
        wait(&status);
        int saved_stdin = dup(STDIN_FILENO);
        dup2(ls_pipe[0], STDIN_FILENO);
        close(ls_pipe[0]);
        send_packet(status, fd);
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdin);
    }
}

void process_pwd_req(int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = 0;
    int pwd_pipe[2];
    if (pipe(pwd_pipe) < 0) {
        len = sprintf(log, "pipe pwd error!\n");
        print_error(log, len);
        return;
    }
    pid_t pwd_pid = fork();
    if (pwd_pid < 0) {
        len = sprintf(log, "fork pwd error!\n");
        print_error(log, len);
        return;
    } else if (pwd_pid == 0) {
        close(pwd_pipe[0]);
        dup2(pwd_pipe[1], STDOUT_FILENO);
        close(pwd_pipe[1]);
        execlp("pwd", "pwd", NULL);
        len = sprintf(log, "execlp pwd error!\n");
        print_error(log, len);
        exit(EXIT_FAILURE);
    } else {
        close(pwd_pipe[1]);
        int status = 0;
        wait(&status);
        int saved_stdin = dup(STDIN_FILENO);
        dup2(pwd_pipe[0], STDIN_FILENO);
        close(pwd_pipe[0]);
        send_packet(status, fd);
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdin);
    }
}

void process_cat_req(const char *rbuf, int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = 0;
    int cat_pipe[2];
    if (pipe(cat_pipe) < 0) {
        len = sprintf(log, "pipe cat error!\n");
        print_error(log, len);
        return;
    }
    pid_t cat_pid = fork();
    if (cat_pid < 0) {
        len = sprintf(log, "fork cat error!\n");
        print_error(log, len);
        return;
    } else if (cat_pid == 0) {
        close(cat_pipe[0]);
        dup2(cat_pipe[1], STDOUT_FILENO);
        close(cat_pipe[1]);
        execlp("cat", "cat", &rbuf[REQ_ARG_SIZE], NULL);
        len = sprintf(log, "execlp cat error!\n");
        print_error(log, len);
        exit(EXIT_FAILURE);
    } else {
        close(cat_pipe[1]);
        int status = 0;
        wait(&status);
        int saved_stdin = dup(STDIN_FILENO);
        dup2(cat_pipe[0], STDIN_FILENO);
        close(cat_pipe[0]);
        send_packet(status, fd);
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdin);
    }
}

void send_packet(int status, int fd) {
    char tbuf[MAX_SIZE_OF_BUF];
    int tlen = 0;
    if (status == EXIT_SUCCESS) {
        tlen = read(STDIN_FILENO, &tbuf[RESP_LEN_SIZE], MAX_SIZE_OF_BUF);
    } else {
        tlen = sprintf(&tbuf[RESP_LEN_SIZE], "Failed to ecexute request!");
    }
    tbuf[0] = tlen & 0xff;
    tbuf[1] = (tlen >> 8) & 0xff;
    send_buf(tbuf, tlen + RESP_LEN_SIZE, fd);
}

void remove_client(server_struct_t *server_c_struct) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Client connection was closed fd: %d!\n",
                      server_c_struct->client_fd);
    print_info(log, len);
    close(server_c_struct->client_fd);
    remove_node(server_c_struct);
}

void remove_node(server_struct_t *server_c_struct) {
    pthread_mutex_lock(&client_list_mutex);
    client_t *curr_node = *server_c_struct->client_list;
    client_t *perv = NULL;
    while (curr_node != NULL) {
        if (curr_node->fd == server_c_struct->client_fd) {
            if (perv == NULL) {
                *server_c_struct->client_list = curr_node->next;
            } else {
                perv->next = curr_node->next;
            }
            free(curr_node);
            break;
        }
        perv = curr_node;
        curr_node = curr_node->next;
    }
    pthread_mutex_unlock(&client_list_mutex);
}

void free_mem(server_struct_t *server_struct) {
    client_t *c_next = NULL;
    pthread_mutex_lock(&client_list_mutex);
    while (*server_struct->client_list != NULL) {
        c_next = (*server_struct->client_list)->next;
        close((*server_struct->client_list)->fd);
        free(*server_struct->client_list);
        *server_struct->client_list = c_next;
    }
    pthread_mutex_unlock(&client_list_mutex);
}

void process_stdin(char *buf, int len, server_struct_t *server_struct) {
    if (strcmp(buf, "exit\n") == 0) {
        pthread_mutex_lock(&queue_mutex);
        server_struct->queue->destroy(server_struct->queue);
        pthread_mutex_unlock(&queue_mutex);
        free_mem(server_struct);
        close(server_struct->server_fd);
        close_endpoint(EXIT_SUCCESS);
    } else if (len > 0 && buf[len - 1] == '\n') {
        write(STDOUT_FILENO, "<< ", 3);
        buf[0] = '\0';
    }
}
