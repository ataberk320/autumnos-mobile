#ifndef LIBATMCHTN_H
#define LIBATMCHTN_H

#include <stdbool.h>
#include <stdint.h>

#define TUNNEL_SIZE 256
#define MSG_LEN 512

typedef struct {
    int32_t head;
    int32_t tail;
    int32_t lock;
    char buffer[TUNNEL_SIZE][MSG_LEN];
} __attribute__((aligned(8))) ChatTunnel;

static inline void ChatTunnel_Lock(ChatTunnel *tunnel) {
	int32_t expected;

	do {
		expected = 0;
	}
	while (!__atomic_compare_exchange_n(&tunnel->lock, &expected, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED));
}

static inline void ChatTunnel_Unlock(ChatTunnel *tunnel)
{
    	__atomic_store_n(&tunnel->lock, 0, __ATOMIC_RELEASE);
}
ChatTunnel* AutumnAPI_Tunnel_Create(const char* name);
ChatTunnel* AutumnAPI_Tunnel_Connect(const char* name);
bool AutumnAPI_Tunnel_ReceiveFromFriend(ChatTunnel *tunnel, char *buffer);
bool AutumnAPI_Tunnel_Send_Msg(ChatTunnel *tunnel, const char *data);

#endif
