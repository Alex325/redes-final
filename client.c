#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>
#include <inttypes.h>

#define RES_SIZE 16
#define REQ_SIZE 16

#define EXEC_COUNT 300
#define WARMUP_COUNT 100
#define MSG_COUNT 1000

typedef struct msg
{
    uint64_t timestamp;
    uint64_t travel_time;
} msg_t;

int send_request(const int sock, const char *req) {
    int bytes_enviados = 0;
    
    while (bytes_enviados < REQ_SIZE) {
        int r = send(sock, req + bytes_enviados, REQ_SIZE - bytes_enviados, 0);
        
        if (r < 0) {
            return -1;
        }
        if (r == 0) {
            return 0;
        }
        
        bytes_enviados += r;
    }
    return bytes_enviados;
}

int recv_response(const int sock, char *req) {
    int bytes_lidos = 0;
    
    while (bytes_lidos < RES_SIZE) {
        int r = recv(sock, req + bytes_lidos, RES_SIZE - bytes_lidos, 0);
        
        if (r < 0) {
            return -1;
        }
        if (r == 0) {
            return 0;
        }
        
        bytes_lidos += r;
    }
    return bytes_lidos;
}

uint64_t now_ns() {

    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);

    return (uint64_t)ts.tv_sec * 1'000'000'000ULL
         + (uint64_t)ts.tv_nsec;
}

typedef enum {TCP, UDP, P_SIZE} protocolo_t;

struct exec_result {
    struct prot_result
    {
        uint64_t out_time[MSG_COUNT];
        uint64_t ret_time[MSG_COUNT];
    } times[2];
};

struct results {
    struct exec_result execs[EXEC_COUNT];
} result = {0};

void export_csv(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) return;

    fprintf(fp, "exec,protocolo,msg_id,out_ns,ret_ns,rtt_ns\n");

    const char *proto_names[2] = {"TCP", "UDP"};

    for (size_t i = 0; i < EXEC_COUNT; i++) {
        for (int p = 0; p < 2; p++) {
            for (size_t j = 0; j < MSG_COUNT; j++) {
                uint64_t out = result.execs[i].times[p].out_time[j];
                uint64_t ret = result.execs[i].times[p].ret_time[j];

                fprintf(fp, "%zu,%s,%zu,%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
                        i, proto_names[p], j, out, ret, out + ret);
            }
        }
    }

    fclose(fp);
}

int main() {

    int udp, tcp;

    udp = socket(AF_INET, SOCK_DGRAM, 0);
    tcp = socket(AF_INET, SOCK_STREAM, 0);

    int flag = 1;
    setsockopt(tcp, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(8080)
    };
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    connect(tcp, (struct sockaddr*)&addr, sizeof(addr));
    connect(udp, (struct sockaddr*)&addr, sizeof(addr));

    msg_t msg = {0};

    const int socks[2] = {tcp, udp};

    //descartar
    for (size_t i = 0; i < 100; i++)
    {
        for (int p = 0; p < 2; p++) {
            const int idx = (i+p)%2;
            const int cur_sock = socks[idx];

            for (size_t j = 0; j < WARMUP_COUNT; j++)
            {
                msg.timestamp = now_ns();
                
                send_request(cur_sock, (char *)&msg);
                
                recv_response(cur_sock, (char *)&msg);
            }

            for (size_t j = 0; j < MSG_COUNT; j++)
            {
                msg.timestamp = now_ns();

                send_request(cur_sock, (char *)&msg);
 
                recv_response(cur_sock, (char *)&msg);

            }
        }
    }

    for (size_t i = 0; i < EXEC_COUNT; i++)
    {
        for (int p = 0; p < 2; p++) {
            const int idx = (1+i+p)%2;
            const int cur_sock = socks[idx];

            for (size_t j = 0; j < WARMUP_COUNT; j++)
            {
                msg.timestamp = now_ns();
                
                send_request(cur_sock, (char *)&msg);
                
                recv_response(cur_sock, (char *)&msg);
            }

            for (size_t j = 0; j < MSG_COUNT; j++)
            {
                msg.timestamp = now_ns();

                send_request(cur_sock, (char *)&msg);
 
                recv_response(cur_sock, (char *)&msg);

                const uint64_t now = now_ns();
                result.execs[i].times[idx].out_time[j] = msg.travel_time;
                result.execs[i].times[idx].ret_time[j] = now - msg.timestamp;

            }
        }
    }
    
    export_csv("results.csv");

    close(udp);
    close(tcp);

}