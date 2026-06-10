#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "log.h"
#include "utils.h"
#include "queue.h"
#include "server.h"

static char term_buf[MAX_SIZE_OF_BUF] = {0};

int main(int argc, const char *argv[]) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    disable_echo();
    if (argc != 2) {
        len = sprintf(log, "Usage: ./bin/server.out <socket_path>\n");
        print_error(log, len); 
        close_endpoint(EXIT_FAILURE);
    }
    unlink(argv[1]);
    int server_fd = setup_server(argv[1]);
    int epoll_fd = init_epoll(server_fd);
    struct epoll_event events[MAX_NUM_OF_EVENTS];
    client_t *client_list = NULL;
    queue_t queue;
    queue_init(&queue);
    len = sprintf(log, "Server is running...\n");
    print_log(log, len);
    echo_stdin("", 0);
    while (1) {
        monitor_events(&queue, &client_list, server_fd, epoll_fd, events);
        process_requests(&queue);
    }
    free_mem(&client_list);
    close(server_fd);
    close(epoll_fd);
    close_endpoint(EXIT_SUCCESS);
}

int setup_server(const char *sock_path) {
    int server_fd = create_unix_socket();
    bind_socket(server_fd, sock_path);
    listen_socket(server_fd);
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Server created successfully!\n");
    print_success(log, len);
    return server_fd;
}

int create_unix_socket() {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Creating UNIX socket...\n");
    print_log(log, len);
    int server_fd = socket(AF_UNIX, SOCK_STREAM, PF_UNSPEC);
    if (server_fd < 0) {
        len = sprintf(log, "Socket creation failed!\n");
        print_error(log, len);
        close_endpoint(EXIT_FAILURE);
    }
    return server_fd;
}

void bind_socket(int server_fd, const char *sock_path) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Binding to socket %s...\n", sock_path);
    print_log(log, len);
    struct sockaddr_un socket_addr = {0};
    socket_addr.sun_family = AF_UNIX;
    strncpy(socket_addr.sun_path, sock_path, strlen(sock_path));
    if (bind(server_fd, (struct sockaddr *)&socket_addr,
             sizeof(struct sockaddr)) < 0) {
        len = sprintf(log, "Socket binding failed!\n");
        print_error(log, len);
        close(server_fd);
        close_endpoint(EXIT_FAILURE);
    }
}

void listen_socket(int server_fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Preparing to listen to the socket...\n");
    print_log(log, len);
    if (listen(server_fd, MAX_LEN_OF_QUEUE) < 0) {
        len = sprintf(log, "Socket listening failed!\n");
        print_error(log, len);
        close(server_fd);
        close_endpoint(EXIT_FAILURE);
    }
}

void monitor_events(queue_t *queue, client_t **c_list, int server_fd,
                    int epoll_fd, struct epoll_event *events) {
    int num_of_fds = epoll_wait(epoll_fd, events, MAX_NUM_OF_EVENTS, -1);
    if (num_of_fds < 0) {
        char log[MAX_SIZE_OF_LOG];
        int len = sprintf(log, "Waiting for events failed!\n");
        print_error(log, len);
        free_mem(c_list);
        close(server_fd);
        close(epoll_fd);
        close_endpoint(EXIT_FAILURE);
    }
    for (int i = 0; i < num_of_fds; ++i) {
        process_ready_events(&events[i], queue, c_list, server_fd, epoll_fd);
    }
}

void process_ready_events(struct epoll_event *event, queue_t *queue,
                          client_t **c_list, int server_fd, int epoll_fd) {
    if ((event->events & EPOLLERR ||
         event->events & EPOLLHUP) &&
        !(event->events & EPOLLIN)) {
        char log[MAX_SIZE_OF_LOG];
        int len = sprintf(log, "Event with errors!\n");
        print_error(log, len);
        close(event->data.fd);
        return;
    }
    if (event->data.fd == STDIN_FILENO) {
        process_stdin_fd(term_buf);
    } else if (event->data.fd == server_fd) {
        process_server_fd(c_list, server_fd, epoll_fd);
    } else {
        process_client_fd(queue, c_list, event->data.fd);
    }
    int len = strlen(term_buf);
    echo_stdin(term_buf, len);
    process_stdin(term_buf, len, server_fd, epoll_fd, c_list);
}

void process_server_fd(client_t **c_list, int server_fd, int epoll_fd) {
    struct sockaddr socket_addr;
    socklen_t socket_len = sizeof(struct sockaddr);
    int client_fd = 0;
    while (1) {
        client_fd = accept(server_fd, &socket_addr, &socket_len);
        if (process_new_client(c_list, client_fd, epoll_fd) != RET_OK) {
            break;
        }
    }
}

int process_new_client(client_t **c_list, int client_fd, int epoll_fd) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    if (client_fd < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return RET_ERR;
        }
        len = sprintf(log, "Accepting client failed!\n");
        print_error(log, len);
        return RET_ERR;
    }
    set_noncblocking(client_fd);
    add_new_event(epoll_fd, client_fd);
    add_new_client(c_list, client_fd);
    len = sprintf(log, "New client was connected fd: %d!\n", client_fd);
    print_info(log, len);
    return RET_OK;
}

void add_new_client(client_t **c_list, int client_fd) {
    client_t *new_client = malloc(sizeof(client_t));
    memset(new_client, 0, sizeof(client_t));
    new_client->fd = client_fd;
    new_client->next = *c_list;
    *c_list = new_client;
}

void process_client_fd(queue_t *queue, client_t **c_list, int fd) {
    char rbuf[MAX_SIZE_OF_BUF];
    int rlen = 0;
    while (1) {
        rlen = recv(fd, rbuf, MAX_SIZE_OF_BUF, 0);
        if (process_received_buf(rbuf, rlen, fd) != RET_OK) {
            break;
        }
        if (process_buf(queue, c_list, fd, rbuf, rlen) != RET_OK) {
            break;
        }
    }
}

client_t *find_client_by_fd(client_t *c_list, int client_fd) {
    while (c_list != NULL) {
        if (c_list->fd == client_fd) {
            return c_list;
        }
        c_list = c_list->next;
    }
    return NULL;
}

int process_buf(queue_t *queue, client_t **c_list, int fd,
                const char *rbuf, int rlen) {
    int ret_val = RET_OK;
    if (rlen == 0) {
        remove_client(c_list, fd);
        ret_val = RET_ERR;
    } else {
        static char packet_buf[MAX_SIZE_OF_BUF] = {0};
        static int rlen_index = 0;
        memcpy(&packet_buf[rlen_index], rbuf, rlen);
        rlen_index += rlen;
        int packet_len = (unsigned char)packet_buf[1];
        packet_len = (packet_len << 8) + (unsigned char)packet_buf[0];
        if (packet_len == rlen_index) {
            packet_buf[packet_len] = '\0';
            request_t request = {0};
            request.fd = fd;
            memcpy(request.req_str, packet_buf, packet_len);
            queue->push(queue, &request);
            rlen_index = 0;
        }
    }
    return ret_val;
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

void remove_client(client_t **c_list, int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Client connection was closed fd: %d!\n",
                      fd);
    print_info(log, len);
    close(fd);
    remove_node(c_list, fd);
}

void remove_node(client_t **list, int fd) {
    client_t *curr_node = *list;
    if (curr_node->fd == fd) {
        *list = curr_node->next;
        free(curr_node);
        return;
    }
    client_t *perv = NULL;
    while (curr_node != NULL) {
        if (curr_node->fd == fd) {
            perv->next = curr_node->next;
            free(curr_node);
            return;
        }
        perv = curr_node;
        curr_node = curr_node->next;
    }
}

void process_requests(queue_t *queue) {
    while (!queue->empty(queue)) {
        process_request(queue->front(queue));
        queue->pop(queue);
    }
}

void free_mem(client_t **c_list) {
    client_t *c_next = NULL;
    while (*c_list != NULL) {
        c_next = (*c_list)->next;
        close((*c_list)->fd);
        free(*c_list);
        *c_list = c_next;
    }
}

void process_stdin(char *buf, int len, int fd,
                   int epoll_fd, client_t **c_list) {
    if (strcmp(buf, "exit\n") == 0) {
        free_mem(c_list);
        close(fd);
        close(epoll_fd);
        close_endpoint(EXIT_SUCCESS);
    } else if (len > 0 && buf[len - 1] == '\n') {
        write(STDOUT_FILENO, "<< ", 3);
        buf[0] = '\0';
    }
}
