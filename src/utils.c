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

void enable_echo() {
    struct termios termios_s;
    tcgetattr(STDIN_FILENO, &termios_s);
    termios_s.c_lflag |= ICANON;
    termios_s.c_lflag |= ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &termios_s);
}

void disable_echo() {
    struct termios termios_s;
    tcgetattr(STDIN_FILENO, &termios_s);
    termios_s.c_lflag &= ~ICANON;
    termios_s.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &termios_s);
}

void set_noncblocking(int sock_fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = 0;
    int flags = fcntl(sock_fd, F_GETFL, 0);
    if (flags < 0) {
        len = sprintf(log, "Getting socket flags failed!\n");
        print_error(log, len);
        return;
    }
    if (fcntl(sock_fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        len = sprintf(log, "Setting socket flags failed!\n");
        print_error(log, len);
        return;
    }
}

int init_epoll(int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len = 0;
    int epoll_fd = epoll_create1(0);
    if (epoll_fd < 0) {
        len = sprintf(log, "Creating epoll failed!\n");
        print_error(log, len);
        close(fd);
        close_endpoint(EXIT_FAILURE);
    }
    set_noncblocking(fd);
    if (add_new_event(epoll_fd, fd) != RET_OK) {
        close(fd);
        close(epoll_fd);
        close_endpoint(EXIT_FAILURE);
    }
    set_noncblocking(STDIN_FILENO);
    if (add_new_event(epoll_fd, STDIN_FILENO) != RET_OK) {
        close(fd);
        close(epoll_fd);
        close_endpoint(EXIT_FAILURE);
    }
    return epoll_fd;
}

int add_new_event(int epoll_fd, int fd) {
    struct epoll_event epoll_ev = {0};
    epoll_ev.events = EPOLLIN | EPOLLERR | EPOLLHUP;
    epoll_ev.data.fd = fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &epoll_ev) < 0) {
        char log[MAX_SIZE_OF_LOG];
        int len = sprintf(log, "Adding to epoll failed!\n");
        print_error(log, len);
        return RET_ERR;
    }
    return RET_OK;
}

void process_stdin_fd(char *buf) {
    char ch;
    static int rlen = 0;
    while (read(STDIN_FILENO, &ch, 1) >= 0) {
        if ((rlen == 0 && (ch == ' ' || ch == '\t' || ch == '\n')) ||
            (rlen > 0 && buf[rlen - 1] == ' ' && ch == ' ') ||
            ch == '\t') {
            /* Do nothing */
        } else if (ch == '\e') {
            read(STDIN_FILENO, &ch, 1);
            read(STDIN_FILENO, &ch, 1);
        } else if (ch == '\b' || ch == DEL_CHAR) {
            rlen = (rlen > 0) ? rlen - 1 : 0;
            buf[rlen] = '\0';
        } else if (ch == '\n') {
            if (buf[rlen - 1] == ' ') {
                --rlen;
            }
            buf[rlen++] = ch;
            buf[rlen] = '\0';
            rlen = 0;
        } else {
            buf[rlen++] = ch;
            buf[rlen] = '\0';
        }
    }
}

int process_received_buf(const char *rbuf, int rlen, int fd) {
    char log[MAX_SIZE_OF_LOG];
    int len;
    if (rlen < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return RET_ERR;
        }
        len = sprintf(log, "Receiving message failed!\n");
        print_error(log, len);
        return RET_ERR;
    }
    len = sprintf(log, "%d byte(s) was received from fd: %d!\n", rlen, fd);
    print_log(log, len);
    print_msg(rbuf, rlen, MESSAGE_IN);
    return RET_OK;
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

void echo_stdin(const char *buf, int len) {
    clear_line();
    write(STDOUT_FILENO, "<< ", 3);
    write(STDOUT_FILENO, buf, len);
}

void clear_line() {
    write(STDOUT_FILENO, "\r\e[K", 4);
}

void close_endpoint(int status) {
    enable_echo();
    exit(status);
}
