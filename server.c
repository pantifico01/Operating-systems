#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <sys/stat.h>
#include "common.h"

#define MAX_PLAYERS 64
#define MAX_GAMES   32

typedef struct {
    int   active;
    int   dead;
    pid_t pid;
    char  login[LOGIN_LEN];
    int   fd;
    int   game;
} player_t;

typedef struct {
    int  active;
    int  started;
    char name[NAME_LEN];
    int  need;
    int  count;
    int  members[MAX_IN_GAME];
    char secret[SECRET_LEN + 1];
} game_t;

static player_t players[MAX_PLAYERS];
static game_t   games[MAX_GAMES];
static volatile sig_atomic_t stop_flag = 0;

static void on_signal(int sig) { (void)sig; stop_flag = 1; }

static void send_text(int pi, int type, const char *text) {
    player_t *p = &players[pi];
    if (!p->active || p->dead) return;
    response_t r;
    memset(&r, 0, sizeof r);
    r.type = type;
    strncpy(r.text, text, sizeof r.text - 1);
    if (write(p->fd, &r, sizeof r) < 0 && errno != EAGAIN)
        p->dead = 1;
}

static void send_to(int pi, const char *text) {
    send_text(pi, RESP_INFO, text);
}

static void broadcast(int g, int except, const char *text) {
    for (int i = 0; i < games[g].count; i++) {
        int pi = games[g].members[i];
        if (pi != except) send_text(pi, RESP_INFO, text);
    }
}

static int find_player(pid_t pid) {
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (players[i].active && players[i].pid == pid) return i;
    return -1;
}

static int find_game(const char *name) {
    for (int i = 0; i < MAX_GAMES; i++)
        if (games[i].active && strcmp(games[i].name, name) == 0) return i;
    return -1;
}

static void make_secret(char *out) {
    char digits[] = "0123456789";
    for (int i = 0; i < SECRET_LEN; i++) {
        int j = i + rand() % (10 - i);
        char t = digits[i]; digits[i] = digits[j]; digits[j] = t;
    }
    memcpy(out, digits, SECRET_LEN);
    out[SECRET_LEN] = '\0';
}

static int valid_guess(const char *s) {
    if (strlen(s) != SECRET_LEN) return 0;
    for (int i = 0; i < SECRET_LEN; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
        for (int j = 0; j < i; j++)
            if (s[i] == s[j]) return 0;
    }
    return 1;
}

static void start_game(int g) {
    game_t *gm = &games[g];
    gm->started = 1;
    make_secret(gm->secret);
    printf("[server] игра '%s' началась (игроков: %d), секрет: %s\n", gm->name, gm->count, gm->secret);
    char buf[TEXT_LEN];
    snprintf(buf, sizeof buf, "Игра '%s' началась! Загадано число из %d различных цифр. Вводите догадки.",
             gm->name, SECRET_LEN);
    broadcast(g, -1, buf);
}

static void join_game(int pi, int g) {
    game_t *gm = &games[g];
    gm->members[gm->count++] = pi;
    players[pi].game = g;
    printf("[server] %s вошёл в игру '%s' (%d/%d)\n", players[pi].login, gm->name, gm->count, gm->need);

    char buf[TEXT_LEN];
    snprintf(buf, sizeof buf, "Игрок %s присоединился (%d/%d).", players[pi].login, gm->count, gm->need);
    broadcast(g, pi, buf);

    snprintf(buf, sizeof buf, "Вы вошли в игру '%s' (%d/%d).", gm->name, gm->count, gm->need);
    send_to(pi, buf);

    if (gm->count == gm->need)
        start_game(g);
    else {
        snprintf(buf, sizeof buf, "Ожидаем ещё игроков: %d.", gm->need - gm->count);
        broadcast(g, -1, buf);
    }
}

static void leave_game(int pi) {
    int g = players[pi].game;
    if (g < 0) return;
    game_t *gm = &games[g];

    for (int i = 0; i < gm->count; i++) {
        if (gm->members[i] == pi) {
            for (int j = i; j < gm->count - 1; j++) gm->members[j] = gm->members[j + 1];
            gm->count--;
            break;
        }
    }
    players[pi].game = -1;
    printf("[server] %s покинул игру '%s'\n", players[pi].login, gm->name);

    if (gm->count == 0) {
        gm->active = 0;
        printf("[server] игра '%s' удалена (нет игроков)\n", gm->name);
        return;
    }
    char buf[TEXT_LEN];
    snprintf(buf, sizeof buf, "Игрок %s покинул игру. Осталось игроков: %d.", players[pi].login, gm->count);
    broadcast(g, -1, buf);
}

static void remove_player(int pi) {
    leave_game(pi);
    printf("[server] %s отключился\n", players[pi].login);
    close(players[pi].fd);
    char path[64];
    snprintf(path, sizeof path, CLIENT_FIFO_FMT, players[pi].pid);
    unlink(path);
    players[pi].active = 0;
}

static void cleanup_dead(void) {
    int changed = 1;
    while (changed) {
        changed = 0;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            if (players[i].active && players[i].dead) {
                remove_player(i);
                changed = 1;
            }
        }
    }
}

static void handle_connect(const request_t *rq) {
    if (find_player(rq->pid) >= 0) return;
    if (rq->arg[0] == '\0' || strlen(rq->arg) >= LOGIN_LEN) return;

    char path[64];
    snprintf(path, sizeof path, CLIENT_FIFO_FMT, rq->pid);
    int fd = open(path, O_WRONLY | O_NONBLOCK);
    if (fd < 0) return;

    int slot = -1;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (!players[i].active) { slot = i; break; }

    player_t *p = NULL;
    if (slot >= 0) {
        p = &players[slot];
        memset(p, 0, sizeof *p);
        p->active = 1;
        p->pid = rq->pid;
        p->fd = fd;
        p->game = -1;
        snprintf(p->login, sizeof p->login, "%s", rq->arg);
    }

    if (slot < 0) {
        response_t r = { RESP_FATAL, "" };
        snprintf(r.text, sizeof r.text, "Сервер переполнен.");
        if (write(fd, &r, sizeof r) < 0) {}
        close(fd);
        return;
    }

    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (i != slot && players[i].active && strcmp(players[i].login, p->login) == 0) {
            send_text(slot, RESP_FATAL, "Этот логин уже занят.");
            close(fd);
            p->active = 0;
            return;
        }
    }
    printf("[server] подключился %s (pid %d)\n", p->login, p->pid);
    char buf[TEXT_LEN];
    snprintf(buf, sizeof buf, "Добро пожаловать, %s! Введите help для списка команд.", p->login);
    send_to(slot, buf);
}

static void handle_request(const request_t *rq) {
    if (rq->type == REQ_CONNECT) { handle_connect(rq); return; }

    int pi = find_player(rq->pid);
    if (pi < 0) return;
    player_t *p = &players[pi];

    char arg[ARG_LEN];
    memcpy(arg, rq->arg, ARG_LEN);
    arg[ARG_LEN - 1] = '\0';

    char buf[TEXT_LEN];

    switch (rq->type) {
    case REQ_CREATE: {
        if (p->game >= 0) { send_to(pi, "Вы уже в игре. Сначала выйдите командой leave."); break; }
        if (arg[0] == '\0' || strlen(arg) >= NAME_LEN) { send_to(pi, "Некорректное имя игры."); break; }
        if (rq->num < 1 || rq->num > MAX_IN_GAME) {
            snprintf(buf, sizeof buf, "Число игроков должно быть от 1 до %d.", MAX_IN_GAME);
            send_to(pi, buf); break;
        }
        if (find_game(arg) >= 0) { send_to(pi, "Игра с таким именем уже существует."); break; }
        int g = -1;
        for (int i = 0; i < MAX_GAMES; i++) if (!games[i].active) { g = i; break; }
        if (g < 0) { send_to(pi, "Достигнут лимит числа игр."); break; }
        memset(&games[g], 0, sizeof games[g]);
        games[g].active = 1;
        memcpy(games[g].name, arg, strlen(arg) + 1);
        games[g].need = rq->num;
        printf("[server] %s создал игру '%s' на %d игроков\n", p->login, arg, rq->num);
        join_game(pi, g);
        break;
    }
    case REQ_JOIN: {
        if (p->game >= 0) { send_to(pi, "Вы уже в игре. Сначала выйдите командой leave."); break; }
        int g = find_game(arg);
        if (g < 0) {
            snprintf(buf, sizeof buf, "Игра '%s' не найдена.", arg);
            send_to(pi, buf); break;
        }
        if (games[g].started) {
            snprintf(buf, sizeof buf, "Игра '%s' уже началась.", arg);
            send_to(pi, buf); break;
        }
        if (games[g].count >= games[g].need) {
            snprintf(buf, sizeof buf, "В игре '%s' нет мест.", arg);
            send_to(pi, buf); break;
        }
        join_game(pi, g);
        break;
    }
    case REQ_FIND: {
        if (p->game >= 0) { send_to(pi, "Вы уже в игре. Сначала выйдите командой leave."); break; }
        int g = -1;
        for (int i = 0; i < MAX_GAMES; i++) {
            if (games[i].active && !games[i].started && games[i].count < games[i].need) { g = i; break; }
        }
        if (g < 0) { send_to(pi, "Подходящих игр нет. Создайте свою: create <имя> <игроков>."); break; }
        snprintf(buf, sizeof buf, "Найдена игра '%s'.", games[g].name);
        send_to(pi, buf);
        join_game(pi, g);
        break;
    }
    case REQ_LIST: {
        int any = 0;
        send_to(pi, "Список игр:");
        for (int i = 0; i < MAX_GAMES; i++) {
            if (!games[i].active) continue;
            any = 1;
            if (games[i].started) {
                snprintf(buf, sizeof buf, "  %s - идёт игра (игроков: %d)", games[i].name, games[i].count);
                send_to(pi, buf);
            } else {
                snprintf(buf, sizeof buf, "  %s - набор игроков (%d/%d)", games[i].name, games[i].count, games[i].need);
                send_to(pi, buf);
            }
        }
        if (!any) send_to(pi, "  (игр нет)");
        break;
    }
    case REQ_GUESS: {
        int g = p->game;
        if (g < 0 || !games[g].started) { send_to(pi, "Вы сейчас не в начавшейся игре."); break; }
        if (!valid_guess(arg)) {
            snprintf(buf, sizeof buf, "Нужно число из %d различных цифр, например 0123.", SECRET_LEN);
            send_to(pi, buf); break;
        }
        game_t *gm = &games[g];
        int bulls = 0, cows = 0;
        for (int i = 0; i < SECRET_LEN; i++) {
            if (arg[i] == gm->secret[i]) bulls++;
            else for (int j = 0; j < SECRET_LEN; j++) if (arg[i] == gm->secret[j]) cows++;
        }
        snprintf(buf, sizeof buf, "%s: %s -> быки: %d, коровы: %d", p->login, arg, bulls, cows);
        broadcast(g, -1, buf);
        if (bulls == SECRET_LEN) {
            snprintf(buf, sizeof buf, "Игрок %s угадал число %s и победил! Игра окончена.", p->login, gm->secret);
            broadcast(g, -1, buf);
            printf("[server] %s выиграл игру '%s'\n", p->login, gm->name);
            for (int i = 0; i < gm->count; i++) players[gm->members[i]].game = -1;
            gm->active = 0;
        }
        break;
    }
    case REQ_LEAVE:
        if (p->game < 0) send_to(pi, "Вы не в игре.");
        else { leave_game(pi); send_to(pi, "Вы вышли из игры."); }
        break;
    case REQ_DISCONNECT:
        remove_player(pi);
        break;
    default:
        break;
    }
}

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stdout, NULL, _IOLBF, 0);
    srand((unsigned)(time(NULL) ^ getpid()));

    unlink(SERVER_FIFO);
    if (mkfifo(SERVER_FIFO, 0666) < 0) { perror("mkfifo"); return 1; }
    chmod(SERVER_FIFO, 0666);
    int fd = open(SERVER_FIFO, O_RDWR);
    if (fd < 0) { perror("open"); unlink(SERVER_FIFO); return 1; }

    for (int i = 0; i < MAX_PLAYERS; i++) players[i].game = -1;
    printf("[server] запущен, канал: %s\n", SERVER_FIFO);

    while (!stop_flag) {
        struct pollfd pfd = { fd, POLLIN, 0 };
        int r = poll(&pfd, 1, -1);
        if (r < 0) { if (errno == EINTR) continue; perror("poll"); break; }
        if (pfd.revents & POLLIN) {
            request_t rq;
            ssize_t n = read(fd, &rq, sizeof rq);
            if (n == (ssize_t)sizeof rq) {
                handle_request(&rq);
                cleanup_dead();
            }
        }
    }

    printf("[server] остановка...\n");
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].active) {
            send_text(i, RESP_FATAL, "Сервер остановлен.");
            close(players[i].fd);
        }
    }
    close(fd);
    unlink(SERVER_FIFO);
    return 0;
}