#include <stdexcept>
#include <cstring>
#include <raylib.h>
#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <unistd.h>
#endif
#include "udp.h"
#include "config.h"

UDP& UDP::get_instance() {
    static UDP instance(config.host.c_str(), 1234);
    return instance;
}

UDP::UDP(const char *host, uint16_t port) : port(port), _state(UDP::State::IDLE) {}

UDP::~UDP() {
    if(ai_result != NULL)
        freeaddrinfo(ai_result);
    if(sock != -1)
        closesocket(sock);
}

void UDP::start(const char *host) {
    if(_state == IDLE || _state == READY || _state == FAILED)
        connection_thread = std::thread(UDP::thread_func, host, this);
}

void UDP::thread_func(const char *host, UDP *udp) {
    udp->_state = UDP::State::RESOLVING;
    if(udp->sock != -1)  {
        closesocket(udp->sock);
        udp->sock = -1;
    }
    if(udp->ai_result != NULL) {
        freeaddrinfo(udp->ai_result);
        udp->sock_addr_info = NULL;
    } 
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;

    int err = getaddrinfo(host, std::to_string(udp->port).c_str(), &hints, &udp->ai_result);
    if(err != 0) {
        TraceLog(LOG_ERROR, "getaddrinfo(): %s", gai_strerror(err));
        udp->_state = THREAD_JOINABLE_FAILURE;
        return;
    }
    struct addrinfo *p;
    for(p = udp->ai_result; p != NULL; p = p->ai_next) {
        udp->sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if(udp->sock != -1) break;
    }
    if(udp->sock == -1) {
        freeaddrinfo(udp->ai_result);
        udp->ai_result = NULL;
        throw std::runtime_error("failed to create socket");
    }
    udp->sock_addr_info = p;
    udp->_state = THREAD_JOINABLE_SUCCESS;
}

bool UDP::send(const char *buf, size_t len) {
    if(_state != READY) return false;
    return sendto(sock, buf, len, 0, sock_addr_info->ai_addr, sock_addr_info->ai_addrlen) == (ssize_t)len;
}

bool UDP::send(const char *s) {
    return send(s, strlen(s));
}

bool UDP::send(std::string s) {
    return send(s.c_str(), s.length());
}

std::string UDP::receive() {
    if(_state != READY) return "";
    char buf[1500] = {0};
    socklen_t inaddr_size = sock_addr_info->ai_addrlen;
    ssize_t bytes = recvfrom(sock, buf, sizeof(buf), 0, sock_addr_info->ai_addr, &inaddr_size);
    if(bytes > 0)
        return std::string(buf, bytes);
    else
        return "";
}

bool UDP::data_available() {
    if(_state != READY) return false;
    fd_set rfds;
    struct timeval tv;
    FD_ZERO(&rfds);
    FD_SET(sock, &rfds);
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    return select(sock + 1, &rfds, NULL, NULL, &tv) > 0;
}

void UDP::update() {
    switch(_state) {
    case IDLE:
    case RESOLVING:
        break;
    case THREAD_JOINABLE_SUCCESS:
        connection_thread.join();
        _state = READY;
        break;
    case THREAD_JOINABLE_FAILURE:
        connection_thread.join();
        _state = FAILED;
        break;
    case READY:
    case FAILED:
        break;
    default: // unreachable
        break;
    }
}

UDP::State UDP::state() const {
    return _state;
}