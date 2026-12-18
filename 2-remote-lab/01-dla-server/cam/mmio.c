/* SPDX-License-Identifier: MIT */
#include "mmio.h"

#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <errno.h>

int mmio_open(struct mmio *m, uint32_t phys, size_t len)
{
    long pg = sysconf(_SC_PAGESIZE);
    uint32_t aligned = phys & ~(uint32_t)(pg - 1);
    uint32_t frag = phys - aligned;

    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (fd < 0)
        return -1;

    void *p = mmap(NULL, len + frag, PROT_READ | PROT_WRITE, MAP_SHARED, fd, aligned);
    int saved = errno;
    close(fd);
    if (p == MAP_FAILED) {
        errno = saved;
        return -1;
    }

    m->base = (volatile uint8_t *)p + frag;
    m->len = len + frag;
    m->phys = phys;
    return 0;
}

void mmio_close(struct mmio *m)
{
    if (m->base) {
        long pg = sysconf(_SC_PAGESIZE);
        void *aligned = (void *)((uintptr_t)m->base & ~(uintptr_t)(pg - 1));
        munmap(aligned, m->len);
        m->base = NULL;
    }
}
