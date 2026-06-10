#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "log.h"
#include "utils.h"
#include "client.h"

static char term_buf[MAX_SIZE_OF_BUF] = {0};

int main(int argc, const char *argv[]) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    if (argc < 2) {
        len = sprintf(log, "Usage: ./bin/client.out <port>\n");
        print_error(log, len); 
        close_endpoint(EXIT_FAILURE);
    }
    int port = atoi(argv[1]);
    client_t client = {0};
    client.fd = setup_client(port);
    pthread_t stdin_thread;
    pthread_create(&stdin_thread, NULL, process_stdin_fd, &client);
    pthread_detach(stdin_thread);
    len = sprintf(log, "Client is running...\n");
    print_log(log, len);
    write(STDOUT_FILENO, "<< ", 3);
    char rbuf[MAX_SIZE_OF_BUF];
    int rlen = 0;
    while (1) {
        rlen = receive_buf(rbuf, client.fd);
        if (rlen == 0) {
            remove_server(&client);
            write(STDOUT_FILENO, "<< ", 3);
            break;
        } else {
            process_buf(rbuf, rlen);
            write(STDOUT_FILENO, "<< ", 3);
        }
    }
    close(client.fd);
    close_endpoint(EXIT_SUCCESS);
}

void *process_stdin_fd(void *arg) {
    client_t *client = (client_t *)arg;
    char ch;
    int rlen = 0;
    while (1) {
        read(STDIN_FILENO, &ch, 1);
        if (ch == DEL_CHAR) {
            rlen = (rlen > 0) ? rlen - 1 : 0;
        } else if (ch == '\n') {
            term_buf[rlen++] = ch;
            term_buf[rlen] = '\0';
            process_stdin(term_buf, rlen - 1, client);
            rlen = 0;
        } else {
            term_buf[rlen++] = ch;
        }
    }
    return NULL;
}

int setup_client(int port) {
    int client_fd = socket(AF_INET, SOCK_STREAM, PF_UNSPEC);
    connect_to_server(client_fd, port);
    return client_fd;
}

void connect_to_server(int server_fd, int port) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Connecting to server...\n");
    print_log(log, len);
    struct sockaddr_in socket_addr = {0};
    socket_addr.sin_family = AF_INET;
    socket_addr.sin_addr.s_addr = INADDR_ANY;
    socket_addr.sin_port = htons(port);
    if (connect(server_fd, (struct sockaddr *)&socket_addr,
                sizeof(socket_addr)) < 0) {
        len = sprintf(log, "Connecting to server failed!\n");
        print_error(log, len);
        close(server_fd);
        close_endpoint(EXIT_FAILURE);
    }
    len = sprintf(log, "Connected to server successfully!\n");
    print_success(log, len);
}

void remove_server(client_t *client) {
    char log[MAX_SIZE_OF_LOG];
    int len = sprintf(log, "Server connection was closed! fd: %d\n",
                      client->fd);
    print_info(log, len);
    close(client->fd);
}

void process_buf(const char *rbuf, int rlen) {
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

void process_stdin(char *rbuf, int rlen, client_t *client) {
    if (rlen > 1) {
        char tbuf[MAX_SIZE_OF_BUF];
        int tlen = 0;
        if (strcmp(rbuf, "exit\n") == 0) {
            close(client->fd);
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
            int len;
            len = sprintf(log, "Invalid command!\n");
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
