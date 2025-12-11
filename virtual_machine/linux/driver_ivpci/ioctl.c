#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <assert.h>
#include <sys/ioctl.h>
#include <linux/types.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/stat.h>

#define IOCTL_MAGIC     ('f')
#define IOCTL_RING      _IOW(IOCTL_MAGIC, 1, uint32_t)
#define IOCTL_WAIT      _IO(IOCTL_MAGIC, 2)
#define IOCTL_IVPOSITION _IOR(IOCTL_MAGIC, 3, uint32_t)
static void usage(void)
{
    printf("Usage: \n"  \
           "  ioctl <devfile> ivposition\n"    \
           "  ioctl <devfile> wait\n"          \
           "  ioctl <devfile> ring <peer_id> <vector_id>\n");
}


int main(int argc, char **argv)
{
    int fd, arg, ret, vector, peer;

    if (argc < 3) {
        usage();
        return -1;
    }

    fd = open(argv[1], O_RDWR);
    assert(fd != -1);

    ret = ioctl(fd, IOCTL_IVPOSITION, &peer);
    printf("IVPOSITION: %d\n", peer);

    if (strcmp(argv[2], "ivposition") == 0) {
        return 0;

    } if (strcmp(argv[2], "wait") == 0) {
        if (argc != 4) { // 需要额外的参数来指定逻辑中断号
            usage();
            return -1;
        }
    
        int expected_vector = atoi(argv[3]); // 从命令行参数获取逻辑中断号
        printf("wait for logical vector: %d\n", expected_vector);
    
        ret = ioctl(fd, IOCTL_WAIT, &expected_vector);
        if (ret < 0) {
            perror("ioctl");
            return -1;
        }
    
        printf("Triggered logical interrupt vector: %d\n", expected_vector);
        char* mem = (char*)mmap(NULL, 1024 * 1024 * 8, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (mem == MAP_FAILED) {
            perror("mmap");
            return -1;
        }

        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 16; ++j) {
                printf("%02X ", *(uint8_t*)(mem + (i * 16 + j)));
            }
            printf("\n");
        }

    } else if (strcmp(argv[2], "ring") == 0) {
        if (argc != 5) {
            usage();
            return -1;
        }
        printf("ring:\n");
        peer = atoi(argv[3]);
        vector = atoi(argv[4]);

        arg = ((peer & 0xffff) << 16) | (vector & 0xffff);
        printf("arg: 0x%x\n", arg);

        ret = ioctl(fd, IOCTL_RING, &arg);

    } else {
        printf("Invalid command: %s\n", argv[2]);
        usage();
        return -1;
    }

    printf("ioctl finished, returned value: %d\n", ret);

    close(fd);

    return 0;
}