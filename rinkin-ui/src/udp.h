#include <cstdint>
#include <cstddef>
#include <string>
#include <thread>
#include <atomic>
#ifdef _WIN32
#include <winsock2.h>
#else
#include <netinet/in.h>
#include <netdb.h>
typedef int SOCKET;
typedef struct sockaddr_in SOCKADDR_IN;
typedef struct sockaddr SOCKADDR;
typedef struct in_addr IN_ADDR;
#define closesocket close
#endif

class UDP {
public:
    enum State { IDLE, RESOLVING, THREAD_JOINABLE_SUCCESS, THREAD_JOINABLE_FAILURE, READY, FAILED };
    static UDP& get_instance();
    void start(const char *host);
    bool ready();
    bool send(const char *buf, size_t len);
    bool send(const char *s);
    bool send(std::string s);
    bool data_available();
    std::string receive();
    void update();
    State state() const;

private:
    UDP(const char *host, uint16_t port);
    ~UDP();
    UDP(const UDP&) = delete;
    UDP& operator=(const UDP&) = delete;
    static void thread_func(const char *host, UDP *);
    struct addrinfo *ai_result;
    struct addrinfo *sock_addr_info;
    SOCKET sock = -1;
    const uint16_t port;
    std::thread connection_thread;
    std::atomic<State> _state;
};