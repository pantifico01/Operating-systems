#ifndef COMMON_H
#define COMMON_H

#include <sys/types.h>

#define SERVER_FIFO     "/tmp/bc_server.fifo"
#define CLIENT_FIFO_FMT "/tmp/bc_client_%d.fifo"

#define LOGIN_LEN    32
#define NAME_LEN     32
#define ARG_LEN      64
#define TEXT_LEN     256
#define SECRET_LEN   4
#define MAX_IN_GAME  8

enum req_type {
    REQ_CONNECT = 1,
    REQ_CREATE,
    REQ_JOIN,
    REQ_FIND,
    REQ_LIST,
    REQ_GUESS,
    REQ_LEAVE,
    REQ_DISCONNECT
};

enum resp_type {
    RESP_INFO = 0,
    RESP_FATAL = 1
};

typedef struct {
    int   type;
    pid_t pid;
    int   num;
    char  arg[ARG_LEN];
} request_t;

typedef struct {
    int  type;
    char text[TEXT_LEN];
} response_t;

#endif