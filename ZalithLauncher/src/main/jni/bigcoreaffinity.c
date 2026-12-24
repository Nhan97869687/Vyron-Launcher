//
// Created by maks on 19.06.2023.
//

#define _GNU_SOURCE // we are GNU GPLv3

#include <linux/limits.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sched.h>
#include <string.h>

#define FREQ_MAX 256
void bigcore_format_cpu_path(char* buffer, unsigned int cpu_core) {
    snprintf(buffer, PATH_MAX, "/sys/devices/system/cpu/cpu%i/cpufreq/cpuinfo_max_freq", cpu_core);
}

void bigcore_set_affinity() {
    char path_buffer[PATH_MAX];
    char freq_buffer[FREQ_MAX];
    char* discard;
    unsigned long core_freqs[256];
    unsigned long max_freq = 0;
    unsigned long min_freq = ~0UL;
    unsigned int corecnt = 0;
    unsigned int big_core_id = 0;
    while (corecnt < 256) {
        bigcore_format_cpu_path(path_buffer, corecnt);
        int corefreqfd = open(path_buffer, O_RDONLY);
        if (corefreqfd == -1) {
            break;
        }
        ssize_t read_count = read(corefreqfd, freq_buffer, FREQ_MAX - 1);
        close(corefreqfd);
        if (read_count <= 0) {
            core_freqs[corecnt] = 0;
            corecnt++;
            continue;
        }
        freq_buffer[read_count] = 0;
        unsigned long core_freq = strtoul(freq_buffer, &discard, 10);
        core_freqs[corecnt] = core_freq;
        if (core_freq >= max_freq) {
            max_freq = core_freq;
            big_core_id = corecnt;
        }
        if (core_freq > 0 && core_freq < min_freq) {
            min_freq = core_freq;
        }
        corecnt++;
    }
    if (corecnt == 0) return;

    printf("bigcore: fastest CPU is %u (%lu Hz), min freq %lu Hz\n", big_core_id, max_freq, min_freq);
    cpu_set_t bigcore_affinity_set;
    CPU_ZERO(&bigcore_affinity_set);
    // Pin to all non-LITTLE cores (or all cores if homogeneous) to avoid single-core bottlenecks
    for (unsigned int i = 0; i < corecnt; i++) {
        if (max_freq == min_freq || core_freqs[i] > min_freq) {
            CPU_SET(i, &bigcore_affinity_set);
        }
    }
    int result = sched_setaffinity(0, sizeof(cpu_set_t), &bigcore_affinity_set);
    if (result != 0) {
        printf("bigcore: setting affinity failed: %s\n", strerror(result));
    } else {
        printf("bigcore: forced current thread onto big cores\n");
    }
}