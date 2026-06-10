#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "log.h"
#include "utils.h"
#include "client.h"

static char term_buf[MAX_SIZE_OF_BUF] = {0};

int main(int argc, const char *argv[]) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    disable_echo();
    if (argc < 2) {
        len = sprintf(log, "Usage: ./bin/client.out <socket_path>\n");
        print_error(log, len); 
        close_endpoint(EXIT_FAILURE);
    }
    client_t client = {0};
    client.fd = setup_client(argv[1]);
    int epoll_fd = init_epoll(client.fd);
    struct epoll_event events[MAX_NUM_OF_EVENTS];
    len = sprintf(log, "Client is running...\n");
    print_log(log, len);
    echo_stdin("", 0);
    while (1) {
        monitor_events(&client, epoll_fd, events);
    }
    close(client.fd);
    close(epoll_fd);
    close_endpoint(EXIT_SUCCESS);
}

int setup_client(const char *sock_path) {
    int client_fd = create_unix_socket();
    connect_to_server(client_fd, sock_path);
    return client_fd;
}

int create_unix_socket() {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Creating UNIX socket...\n");
    print_log(log, len);
    int client_fd = socket(AF_UNIX, SOCK_STREAM, PF_UNSPEC);
    if (client_fd < 0) {
        len = sprintf(log, "Socket creation failed!\n");
        print_error(log, len);
        close_endpoint(EXIT_FAILURE);
    }
    return client_fd;
}

void connect_to_server(int server_fd, const char *sock_path) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Connecting to server...\n");
    print_log(log, len);
    struct sockaddr_un socket_addr = {0};
    socket_addr.sun_family = AF_UNIX;
    strncpy(socket_addr.sun_path, sock_path, strlen(sock_path));
    if (connect(server_fd, (struct sockaddr *)&socket_addr,
                sizeof(struct sockaddr)) < 0) {
        len = sprintf(log, "Connecting to server failed!\n");
        print_error(log, len);
        close(server_fd);
        close_endpoint(EXIT_FAILURE);
    }
    len = sprintf(log, "Connected to server successfully!\n");
    print_success(log, len);
}

void monitor_events(client_t *client, int epoll_fd,
                    struct epoll_event *events) {
    int num_of_fds = epoll_wait(epoll_fd, events, MAX_NUM_OF_EVENTS, -1);
    if (num_of_fds < 0) {
        char log[MAX_SIZE_OF_LOG];
        int len = sprintf(log, "Waiting for events failed!\n");
        print_error(log, len);
        close(client->fd);
        close(epoll_fd);
        close_endpoint(EXIT_FAILURE);
    }
    for (int i = 0; i < num_of_fds; ++i) {
        process_ready_events(&events[i], client, epoll_fd);
    }
}

void process_ready_events(struct epoll_event *event, client_t *client,
                          int epoll_fd) {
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
    } else {
        process_server_fd(client);
    }
    int len = strlen(term_buf);
    echo_stdin(term_buf, len);
    process_stdin(term_buf, len - 1, client, epoll_fd);
}

void process_server_fd(client_t *client) {
    char rbuf[MAX_SIZE_OF_BUF];
    int rlen = 0;
    while (1) {
        rlen = recv(client->fd, rbuf, MAX_SIZE_OF_BUF, 0);
        if (process_received_buf(rbuf, rlen, client->fd) != RET_OK) {
            break;
        }
        if (process_buf(client, rbuf, rlen) != RET_OK) {
            break;
        }
    }
}

int process_buf(client_t *client, const char *rbuf, int rlen) {
    int ret_val = RET_OK;
    if (rlen == 0) {
        remove_server(client);
        ret_val = RET_ERR;
    } else {
        static char packet_buf[MAX_SIZE_OF_BUF] = {0};
        static int rlen_index = 0;
        memcpy(&packet_buf[rlen_index], rbuf, rlen);
        rlen_index += rlen;
        int packet_len = (unsigned char)packet_buf[1];
        packet_len = (packet_len << 8) + (unsigned char)packet_buf[0];
        if (packet_len == rlen_index - RESP_LEN_SIZE) {
            packet_buf[packet_len + RESP_LEN_SIZE] = '\0';
            print_msg(&packet_buf[RESP_LEN_SIZE], packet_len, MESSAGE_IN);
            rlen_index = 0;
        }
    }
    return ret_val;
}

void remove_server(client_t *client) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Server connection was closed! fd: %d\n",
                      client->fd);
    print_info(log, len);
    close(client->fd);
}

void process_stdin(char *rbuf, int rlen, client_t *client, int epoll_fd) {
    if (rlen > 0 && rbuf[rlen] == '\n') {
        char tbuf[MAX_SIZE_OF_BUF];
        int tlen = 0;
        if (strcmp(rbuf, "exit\n") == 0) {
            close(client->fd);
            close(epoll_fd);
            close_endpoint(EXIT_SUCCESS);
        } else if (strcmp(rbuf, "help\n") == 0) {
            print_man();
        } else if (strncmp(rbuf, LS_REQ, LS_REQ_LEN) == 0) {
            tlen = req_ls(&rbuf[LS_REQ_LEN], rlen - LS_REQ_LEN,
                          &tbuf[REQ_LEN_SIZE]);
        } else if (strncmp(rbuf, PWD_REQ, PWD_REQ_LEN) == 0) {
            tlen = req_pwd(&rbuf[PWD_REQ_LEN], rlen - PWD_REQ_LEN,
                           &tbuf[REQ_LEN_SIZE]);
        } else if (strncmp(rbuf, CAT_REQ, CAT_REQ_LEN) == 0) {
            tlen = req_cat(&rbuf[CAT_REQ_LEN], rlen - CAT_REQ_LEN,
                           &tbuf[REQ_LEN_SIZE]);
        } else {
            char log[MAX_SIZE_OF_LOG];
            int len = sprintf(log, "Invalid request!\n");
            print_error(log, len);
        }
        if (tlen > 0) {
            tlen += 2;
            tbuf[0] = tlen & 0xff;
            tbuf[1] = (tlen >> 8) & 0xff;
            send_buf(tbuf, tlen, client->fd);
        }
        rbuf[0] = '\0';
        write(STDOUT_FILENO, "<< ", 3);
    }
}

void print_man() {
    char log[MAX_SIZE_OF_LOG];
    int len;
    len = sprintf(log, LS_REQ);
    len += sprintf(&log[LS_REQ_LEN], " <path>\n");
    print_log(log, len);
    len = sprintf(log, PWD_REQ);
    len += sprintf(&log[PWD_REQ_LEN], "\n");
    print_log(log, len);
    len = sprintf(log, CAT_REQ);
    len += sprintf(&log[CAT_REQ_LEN], " <absolute_path>\n");
    print_log(log, len);
}

int req_ls(const char *rbuf, int rlen, char *tbuf) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    int ret_val = RET_ERR;
    if (rbuf[0] == ' ') {
        tbuf[0] = REQ_TYPE_LS & 0xff;
        tbuf[1] = (REQ_TYPE_LS >> 8) & 0xff;
        --rlen;
        tbuf[2] = rlen & 0xff;
        tbuf[3] = (rlen >> 8) & 0xff;
        memcpy(&tbuf[4], &rbuf[1], rlen);
        ret_val = rlen + 4;
    } else if (rbuf[0] == '\n') {
        len = sprintf(log, "Too few arguments!\n");
        print_error(log, len);
    } else {
        len = sprintf(log, "Invalid request!\n");
        print_error(log, len);
    }
    return ret_val;
}

int req_pwd(const char *rbuf, int rlen, char *tbuf) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    int ret_val = RET_ERR;
    if (rlen > 0 && rbuf[0] == ' ') {
        len = sprintf(log, "Too few arguments!\n");
        print_error(log, len);
    } else if (rbuf[0] == '\n') {
        tbuf[0] = REQ_TYPE_PWD & 0xff;
        tbuf[1] = (REQ_TYPE_PWD >> 8) & 0xff;
        tbuf[2] = tbuf[3] = 0;
        ret_val = 4;
    } else {
        len = sprintf(log, "Invalid request!\n");
        print_error(log, len);
    }
    return ret_val;
}

int req_cat(const char *rbuf, int rlen, char *tbuf) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    int ret_val = RET_ERR;
    if (rbuf[0] == ' ') {
        tbuf[0] = REQ_TYPE_CAT & 0xff;
        tbuf[1] = (REQ_TYPE_CAT >> 8) & 0xff;
        --rlen;
        tbuf[2] = rlen & 0xff;
        tbuf[3] = (rlen >> 8) & 0xff;
        memcpy(&tbuf[4], &rbuf[1], rlen);
        ret_val = rlen + 4;
    } else if (rbuf[0] == '\n') {
        len = sprintf(log, "Too few arguments!\n");
        print_error(log, len);
    } else {
        len = sprintf(log, "Invalid request!\n");
        print_error(log, len);
    }
    return ret_val;
}
