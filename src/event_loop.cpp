#include "event_loop.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <sys/timerfd.h>
#include <unistd.h>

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

    m_events.resize(static_cast<std::size_t>(max_events));
    m_periodic_tasks.reserve(EVLOOP_INITIAL_SIZE);
}

void EventLoop::add_callback(Closure& closure){
    if(epoll_add(m_epoll_fd.get(), closure.fd, EPOLLIN, &closure) < 0){
        std::perror("Epoll register callback");
    }
}

void EventLoop::add_periodic_task(int seconds, std::uint64_t nanoseconds, Closure closure){
    if(seconds < 0 || nanoseconds >= 1'000'000'000 ||
       (seconds == 0 && nanoseconds == 0)){
        throw std::invalid_argument("period must be positive with nanoseconds below one second");
    }

    auto task = std::make_unique<PeriodicTask>();
    task->closure = std::move(closure);
    task->timer_fd = FileD{timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK)};
    const int fd = task->timer_fd.get();
    if(fd < 0){
        std::perror("timerfd_create");
        return;
    }

    itimerspec timer{};
    timer.it_value.tv_sec = seconds;
    timer.it_value.tv_nsec = static_cast<long>(nanoseconds);
    timer.it_interval = timer.it_value;
    if(timerfd_settime(fd, 0, &timer, nullptr) < 0){
        std::perror("timerfd_settime");
        return;
    }

    task->closure.fd = task->timer_fd.get();
    task->closure.type = EventType::Timer;

    // Timers stay registered after each read. Socket callbacks use one-shot epoll.
    epoll_event event {};
    event.events = EPOLLIN;
    event.data.ptr = &task->closure;
    m_periodic_tasks.push_back(std::move(task));
    if(epoll_ctl(m_epoll_fd.get(), EPOLL_CTL_ADD, fd, &event) < 0){
        std::perror("epoll_ctl: register timer");
        m_periodic_tasks.pop_back();
    }
}

int EventLoop::wait(){
    for(;;){
        const int ready = epoll_wait(m_epoll_fd.get(), m_events.data(),
                                     static_cast<int>(m_events.size()), m_timeout);
        if(ready < 0){
            if(errno == EINTR){
                continue;
            }
            m_status = errno;
            return -1;
        }

        for(int i = 0; i < ready; ++i){
            const auto& event = m_events[i];
            auto* closure = static_cast<Closure*>(event.data.ptr);
            const auto periodic = std::find_if(
                m_periodic_tasks.begin(), m_periodic_tasks.end(),
                [closure](const auto& task){ return &task->closure == closure; });

            if(periodic != m_periodic_tasks.end()){
                std::uint64_t expirations{};
                ssize_t bytes;
                do {
                    bytes = read((*periodic)->timer_fd.get(), &expirations,
                                 sizeof(expirations));
                } while(bytes < 0 && errno == EINTR);

                if(bytes < 0 && errno == EAGAIN){
                    continue;
                }
                if(bytes != static_cast<ssize_t>(sizeof(expirations))){
                    m_status = bytes < 0 ? errno : EIO;
                    return -1;
                }
            }

            // Dispatch hangups and socket errors so the descriptor owner can
            // observe EOF or the socket error and decide when to close it.
            closure->call(*this, *closure);
        }
    }
}

int EventLoop::rearm_callback_read(Closure& closure){
    return epoll_mod(m_epoll_fd.get(), closure.fd, EPOLLIN, &closure);
}

int EventLoop::rearm_callback_write(Closure& closure){
    return epoll_mod(m_epoll_fd.get(), closure.fd, EPOLLOUT, &closure);
}

int EventLoop::del_callback(Closure& closure){
    return epoll_del(m_epoll_fd.get(), closure.fd);
}

}

namespace {

/* wrappers used to add, modify or remove entries in the interest list of
   the epoll instance referred to by the file descriptor epollfd
*/
int epoll_add(int epollfd, int fd, std::uint32_t events, void* ptr){
    epoll_event ev {};
    ev.data.ptr = ptr;
    ev.events = events | EPOLLET | EPOLLONESHOT;
    // epoll_ctl adds items (file descriptors) to the interest list
    return epoll_ctl(epollfd, EPOLL_CTL_ADD, fd, &ev);
}

int epoll_mod(int epollfd, int fd, std::uint32_t events, void* ptr){
    epoll_event ev {};
    ev.data.ptr = ptr;
    ev.events = events | EPOLLET | EPOLLONESHOT;
    return epoll_ctl(epollfd, EPOLL_CTL_MOD, fd, &ev);
}

int epoll_del(int epollfd, int fd){
    return epoll_ctl(epollfd, EPOLL_CTL_DEL, fd, nullptr);
}

}


