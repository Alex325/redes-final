#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <time.h>
#include <unistd.h>

#define RES_SIZE 16
#define REQ_SIZE 16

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

int main() {

    int sockudp = socket(AF_INET, SOCK_DGRAM, 0);

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(8080)
    };
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    bind(sockudp, (const struct sockaddr *)&addr, sizeof(addr));

    msg_t msg = {0};
    socklen_t len = sizeof(addr);

    recvfrom(sockudp, &msg, sizeof(msg), 0, (struct sockaddr *)&addr, &len);
    connect(sockudp, (struct sockaddr *)&addr, len);

    uint64_t now = now_ns();
    msg.travel_time = now - msg.timestamp;
    msg.timestamp = now;
    send_request(sockudp, (char *)&msg);

    while (1) {
        recv_response(sockudp, (char *)&msg);

        now = now_ns();
        uint64_t travel_time = now - msg.timestamp;

        if (msg.timestamp == 0 && msg.travel_time == 0) break;

        msg.timestamp = now;
        msg.travel_time = travel_time;

        send_request(sockudp, (char *)&msg);
    }

    close(sockudp);

}