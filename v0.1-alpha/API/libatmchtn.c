#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include "../include/libatmchtn.h"
#include "../include/SymbolTable/table.h"
#include <stdio.h>
#include <string.h>

ChatTunnel* AutumnAPI_Tunnel_Create(const char* name)
{
    if (!name) return NULL;

    char path[128];
    snprintf(path, sizeof(path), "/%s.tun", name);

    int fd = shm_open(path, O_CREAT | O_RDWR, 0666);
    if (fd < 0) return NULL;

    if (ftruncate(fd, sizeof(ChatTunnel)) == -1) {
        close(fd);
        return NULL;
    }

    ChatTunnel *tunnel = mmap(NULL, sizeof(ChatTunnel),
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (tunnel == MAP_FAILED) return NULL;

    __atomic_store_n(&tunnel->head, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&tunnel->tail, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&tunnel->lock, 0, __ATOMIC_RELEASE);

    return tunnel;
}

ChatTunnel* AutumnAPI_Tunnel_Connect(const char* name)
{
    if (!name) return NULL;

    char path[128];
    snprintf(path, sizeof(path), "/%s.tun", name);

    int fd = shm_open(path, O_RDWR, 0666);
    if (fd < 0) return NULL;

    ChatTunnel *tunnel = mmap(NULL, sizeof(ChatTunnel),
        PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    return tunnel == MAP_FAILED ? NULL : tunnel;
}

bool AutumnAPI_Tunnel_ReceiveFromFriend(ChatTunnel *tunnel, char *buffer)
{
    if (!tunnel || !buffer) return false;

    ChatTunnel_Lock(tunnel);

    int head = tunnel->head;
    if (head == tunnel->tail) {
        ChatTunnel_Unlock(tunnel);
        return false;
    }

    memcpy(buffer, tunnel->buffer[head], MSG_LEN);
    buffer[MSG_LEN - 1] = '\0';
    tunnel->head = (head + 1) % TUNNEL_SIZE;

    ChatTunnel_Unlock(tunnel);
    return true;
}

bool AutumnAPI_Tunnel_Send_Msg(ChatTunnel *tunnel, const char *data)
{
    if (!tunnel || !data) return false;

    ChatTunnel_Lock(tunnel);

    int tail = tunnel->tail;
    int next_tail = (tail + 1) % TUNNEL_SIZE;

    if (next_tail == tunnel->head) {
        ChatTunnel_Unlock(tunnel);
        return false;
    }

    memset(tunnel->buffer[tail], 0, MSG_LEN);
    strncpy(tunnel->buffer[tail], data, MSG_LEN - 1);
    tunnel->tail = next_tail;

    ChatTunnel_Unlock(tunnel);
    return true;
}

void api_init(SYM_TAB* target_symb)
{
    static CHAT_TUN_API chtn_api = {
        .Create = AutumnAPI_Tunnel_Create,
        .Connect = AutumnAPI_Tunnel_Connect,
        .Receive = AutumnAPI_Tunnel_ReceiveFromFriend,
        .Send = AutumnAPI_Tunnel_Send_Msg
    };

    if (target_symb)
        target_symb->tun = &chtn_api;
}
