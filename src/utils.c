#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>

#include "utils.h"
#include "log.h"

int receive_buf(char *rbuf, int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    int rlen = recv(fd, rbuf, MAX_SIZE_OF_BUF, 0);
    if (rlen < 0) {
        len = sprintf(log, "Receiving message failed!\n");
        print_error(log, len);
        return rlen;
    }
    len = sprintf(log, "%d byte(s) was received from fd: %d!\n", rlen, fd);
    print_log(log, len);
    print_msg(rbuf, rlen, MESSAGE_IN);
    return rlen;
}

int send_buf(const char *buf, int slen, int fd) {
    int tlen = send(fd, buf, slen, 0);
    char log[MAX_SIZE_OF_LOG];
    int len;
    if (tlen < 0) {
        len = sprintf(log, "Sending message failed!\n");
        print_error(log, len);
        return tlen;
    }
    len = sprintf(log, "%d byte(s) was sent to fd: %d!\n", tlen, fd);
    print_log(log, len);
    print_msg(buf, tlen, MESSAGE_OUT);
    return tlen;
}

void clear_line() {
    write(STDOUT_FILENO, "\r\e[K", 4);
}

void close_endpoint(int status) {
    exit(status);
}
