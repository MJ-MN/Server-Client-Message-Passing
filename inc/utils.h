#pragma once

#define MAX_SIZE_OF_BUF 256

#define RET_OK 1
#define RET_ERR 0

#define DEL_CHAR 127

#define LS_REQ "ls"
#define LS_REQ_LEN 2
#define PWD_REQ "pwd"
#define PWD_REQ_LEN 3
#define CAT_REQ "cat"
#define CAT_REQ_LEN 3

#define REQ_LEN_SIZE 2
#define REQ_TYPE_SIZE 2
#define REQ_ARG_SIZE 2

#define RESP_LEN_SIZE 2

#define ANSI_RESET_ALL "\e[00m"
#define ANSI_COLOR_BLK "\e[30m"
#define ANSI_COLOR_RED "\e[31m"
#define ANSI_COLOR_GRN "\e[32m"
#define ANSI_COLOR_YLW "\e[33m"
#define ANSI_COLOR_BLU "\e[34m"
#define ANSI_COLOR_MGN "\e[35m"
#define ANSI_COLOR_CYN "\e[36m"
#define ANSI_COLOR_WHT "\e[37m"
#define ANSI_CODE_LEN 5

enum request_type {
    REQ_TYPE_LS = 0,
    REQ_TYPE_PWD,
    REQ_TYPE_CAT
};

typedef struct client {
    struct client *next;
    int fd;
} client_t;

int receive_buf(char *rbuf, int fd);
int send_buf(const char *buf, int slen, int fd);
void clear_line();
void close_endpoint(int status);
