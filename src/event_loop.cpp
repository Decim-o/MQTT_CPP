#include "event_loop.hpp"

#include <cerrno>
#include <stdexcept>
#include <system_error>

namespace {

constexpr std::size_t EVLOOP_INITIAL_SIZE {4};

int epoll_add(int epollfd, int fd, std::uint32_t events, void* ptr);
int epoll_mod(int epollfd, int fd, std::uint32_t events, void* ptr);
int epoll_del(int epollfd, int fd);

} // anonymous namespace

namespace Network {

EventLoop::EventLoop(int max_events, int timeout)
    : m_timeout {timeout}
{
    if(max_events <= 0){
        throw std::invalid_argument(
                "max_events must be greater than zero"
        );
    }
        
    if(timeout < -1){
        throw std::invalid_argument(
                "timeout must be greater than or equal to -1"
        );
    }
}





}


