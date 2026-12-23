#include <linux/if.h>
#include "../include/SymbolTable/table.h"

extern SYM_TAB* symb;

int AutumnAPI_EthOn(const char *ifname) {
	if (symb && symb->eth && symb->eth->InterfaceSetup)
		return symb->eth->InterfaceSetup(ifname, IFF_UP, 1);
	return -1;
}

int AutumnAPI_EthOff(const char *ifname) {
	if (symb && symb->eth && symb->eth->InterfaceSetup)
		return symb->eth->InterfaceSetup(ifname, IFF_UP, 0);
	return -1;
}

void api_init(SYM_TAB* target_symb) {
	static CONNECTION_API conn_api = {
		.On = AutumnAPI_EthOn,
		.Off = AutumnAPI_EthOff
	};
	if (target_symb) {
		target_symb->conn = &conn_api;
	}
}


