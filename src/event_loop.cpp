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

    m_epoll_fd = FileD{
        epoll_create1(EPOLL_CLOEXEC)
    };

    if(m_epoll_fd.get() == -1){
        throw std::system_error(
                errno,
                std::generic_category(), // ???
                "epoll_create1"
        );
    }

    m_periodic_tasks.reserve(EVLOOP_INITIAL_SIZE);
}



}

namespace {

/* wrappers used to add, modify or remove entries in the interest list of
   the epoll instance referred to by the file descriptor epollfd
*/
int epoll_add(int epollfd, int fd, std::uint32_t events, void* ptr){
    // epoll data is a union
    epoll_event ev {};

    if(ptr != nullptr){
        ev.data.ptr = ptr;
    }
    else{
        ev.data.fd = fd;
    }

    ev.events = events | EPOLLET | EPOLLONESHOT;
    // epoll_ctl adds items (file descriptors) to the interest list
    return epoll_ctl(epollfd, EPOLL_CTL_ADD, fd, &ev);
}

int epoll_mod(int epollfd, int fd, std::uint32_t events, void* ptr){
    epoll_event ev {};

    if(ptr != nullptr){
        ev.data.ptr = ptr;
    }
    else{
        ev.data.fd = fd;
    }

    ev.events = events | EPOLLET | EPOLLONESHOT;
    return epoll_ctl(epollfd, EPOLL_CTL_MOD, fd, &ev);
}

int epoll_del(int epollfd, int fd){
    return epoll_ctl(epollfd, EPOLL_CTL_DEL, fd, nullptr);
}

}


