#pragma once

#define MAX_NUM_OF_EVENTS 4

void *process_stdin_fd(void *arg);
int setup_client(int port);
void connect_to_server(int server_fd, int port);
void remove_server(client_t *client);
void process_buf(const char *rbuf, int rlen);
void process_stdin(char *buf, int rlen, client_t *client);
void print_man();
int req_ls(const char *rbuf, int rlen, char *tbuf);
int req_pwd(const char *rbuf, int rlen, char *tbuf);
int req_cat(const char *rbuf, int rlen, char *tbuf);
