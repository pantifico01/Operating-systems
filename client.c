#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <poll.h>
#include <ctype.h>
#include <sys/stat.h>
#include "common.h"

static char my_fifo[64];
static int  rfd = -1;
static int  sfd = -1;
static volatile sig_atomic_t stop_flag = 0;

static void on_signal(int sig) { (void)sig; stop_flag = 1; }

static void send_req(int type, int num, const char *arg) {
    request_t r;
    memset(&r, 0, sizeof r);
    r.type = type;
    r.pid = getpid();
    r.num = num;
    if (arg) snprintf(r.arg, sizeof r.arg, "%s", arg);
    if (write(sfd, &r, sizeof r) < 0 && errno != EAGAIN)
        fprintf(stderr, "Не удалось отправить запрос серверу (он остановлен?)\n");
}

static void print_help(void) {
    printf("Команды:\n"
           "  create <имя> <N>  - создать игру на N игроков (1..%d)\n"
           "  join <имя>        - присоединиться к игре по имени\n"
           "  find              - найти подходящую игру автоматически\n"
           "  list              - список игр\n"
           "  guess <число>     - догадка (или просто введите %d различных цифры)\n"
           "  leave             - выйти из текущей игры\n"
           "  quit              - выйти из программы\n",
           MAX_IN_GAME, SECRET_LEN);
}

static int all_digits(const char *s) {
    if (!*s) return 0;
    for (; *s; s++) if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}

static void cleanup(void) {
    if (sfd >= 0 && my_fifo[0]) send_req(REQ_DISCONNECT, 0, NULL);
    if (rfd >= 0) close(rfd);
    if (sfd >= 0) close(sfd);
    if (my_fifo[0]) unlink(my_fifo);
}

static int read_server(void) {
    response_t r;
    for (;;) {
        ssize_t n = read(rfd, &r, sizeof r);
        if (n != (ssize_t)sizeof r) return 0;
        printf("%s\n", r.text);
        fflush(stdout);
        if (r.type == RESP_FATAL) return 1;
    }
}

int main(void) {
    char line[256];

    printf("Введите логин: ");
    fflush(stdout);
    if (!fgets(line, sizeof line, stdin)) return 0;
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0' || strlen(line) >= LOGIN_LEN || strchr(line, ' ')) {
        fprintf(stderr, "Логин должен быть без пробелов, длиной 1..%d символов.\n", LOGIN_LEN - 1);
        return 1;
    }
    char login[LOGIN_LEN];
    snprintf(login, sizeof login, "%s", line);

    signal(SIGPIPE, SIG_IGN);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    sfd = open(SERVER_FIFO, O_WRONLY | O_NONBLOCK);
    if (sfd < 0) { fprintf(stderr, "Сервер не запущен.\n"); return 1; }

    snprintf(my_fifo, sizeof my_fifo, CLIENT_FIFO_FMT, getpid());
    unlink(my_fifo);
    if (mkfifo(my_fifo, 0600) < 0) { perror("mkfifo"); my_fifo[0] = '\0'; close(sfd); return 1; }
    rfd = open(my_fifo, O_RDWR | O_NONBLOCK);
    if (rfd < 0) { perror("open"); unlink(my_fifo); my_fifo[0] = '\0'; close(sfd); return 1; }

    send_req(REQ_CONNECT, 0, login);

    int done = 0;
    while (!done && !stop_flag) {
        struct pollfd fds[2] = { { 0, POLLIN, 0 }, { rfd, POLLIN, 0 } };
        int r = poll(fds, 2, -1);
        if (r < 0) { if (errno == EINTR) continue; break; }

        if (fds[1].revents & POLLIN) {
            if (read_server()) { done = 1; break; }
        }
        if (fds[0].revents & (POLLIN | POLLHUP)) {
            if (!fgets(line, sizeof line, stdin)) { break; }
            line[strcspn(line, "\r\n")] = '\0';

            char cmd[ARG_LEN], name[ARG_LEN];
            int cnt;
            if (sscanf(line, "%63s", cmd) != 1) continue;

            if (!strcmp(cmd, "create")) {
                if (sscanf(line, "%*s %63s %d", name, &cnt) != 2) printf("Использование: create <имя> <N>\n");
                else if (strlen(name) >= NAME_LEN) printf("Слишком длинное имя игры.\n");
                else send_req(REQ_CREATE, cnt, name);
            } else if (!strcmp(cmd, "join")) {
                if (sscanf(line, "%*s %63s", name) != 1) printf("Использование: join <имя>\n");
                else send_req(REQ_JOIN, 0, name);
            } else if (!strcmp(cmd, "find")) {
                send_req(REQ_FIND, 0, NULL);
            } else if (!strcmp(cmd, "list")) {
                send_req(REQ_LIST, 0, NULL);
            } else if (!strcmp(cmd, "guess")) {
                if (sscanf(line, "%*s %63s", name) != 1) printf("Использование: guess <число>\n");
                else send_req(REQ_GUESS, 0, name);
            } else if (all_digits(cmd)) {
                send_req(REQ_GUESS, 0, cmd);
            } else if (!strcmp(cmd, "leave")) {
                send_req(REQ_LEAVE, 0, NULL);
            } else if (!strcmp(cmd, "quit") || !strcmp(cmd, "exit")) {
                break;
            } else if (!strcmp(cmd, "help")) {
                print_help();
            } else {
                printf("Неизвестная команда. Введите help.\n");
            }
        }
    }

    if (done) {
        close(rfd);
        close(sfd);
        unlink(my_fifo);
        return 0;
    }
    cleanup();
    return 0;
}