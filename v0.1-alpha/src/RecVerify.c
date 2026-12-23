
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>

#define RECOVERY_STAT "/asys/ctrl/recovery/stat"
#define RECOVERY_KERNEL "/boot/reckrnl"
#define RECOVERY_INITRAMFS "/boot/rckrnlfs.cpio.gz"

int main(void) {
	FILE *fp = fopen(RECOVERY_STAT, "r");
	if (!fp) {
		printf("RecVerify: recovery storage unavailable; continuing normal boot.\n");
		return 0;
	}
	if (!fp) {
		perror("Status toggle");
		return 1;
	}

	char state[16] = {0};

	if (!fgets(state, sizeof(state), fp)) {
        	fclose(fp);
        	fprintf(stderr, "RecVerify: cannot read recovery.stat\n");
        	return 1;
    	}

	fclose(fp);

	state[strcspn(state, "\r\n")] = '\0';

	if (strcmp(state, "0") == 0) return 0;

	if (strcmp(state, "1") != 0) {
        	fprintf(stderr, "RecVerify: invalid recovery state: %s\n", state);
        	return 1;
    	}

	printf("Recovery requested.\n");

	if (access(RECOVERY_KERNEL, R_OK) != 0) {
		perror("reckrnl");
		return 1;
	}

	if (access(RECOVERY_INITRAMFS, R_OK) != 0) {
        	perror("initramfs");
        	return 1;
    	}

	pid_t pid = fork();

	if (pid < 0) {
		perror("RecVerify: fork");
		return 1;
	}

	if (pid == 0) {
        	execlp("kexec", "kexec", "-l", RECOVERY_KERNEL, "--initrd=" RECOVERY_INITRAMFS, "--command-line=console=ttyS0,115200 rdinit=/bin/RecVerify",(char *)NULL);

        	perror("RecVerify: kexec load");
        	_exit(127);
    	}

	int status;
	pid_t result;

	do {
		result = waitpid(pid, &status, 0);
	} while (result < 0 && errno == EINTR);

	if (result < 0) {
		perror ("RecVerify: waitpid");
		return 1;
	}

	
    	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        	fprintf(stderr, "RecVerify: kernel loading failed.\n");
        	return 1;
    	}

    	printf("RecVerify: executing Recovery kernel.\n");

    	execlp("kexec", "kexec", "-e", (char *)NULL);

    	perror("RecVerify: kexec execute");
    	return 1;
}


