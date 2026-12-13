#ifndef EVENT_LOOP_HPP
#define EVENT_LOOP_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include <sys/epoll.h>

#include "network.hpp"

namespace Network {

class EventLoop;
struct Closure;
enum class EventType {
    Socket,
    Timer,
};

using Callback = void (*)(EventLoop&, Closure&);

struct Closure{
    int fd {-1};
    EventType {EventType::Socket};
    std::vector<std::uint8_t> payload {};
    Callback call {};

};

struct PeriodicTask {
    FileD timer_fd {};
    Closure closure {};
};

class EventLoop {
public:
    EventLoop(int max_events, int timeout);

    EventLoop(const EventLoop&) = delete;
    EventLoop& operator=(const EventLoop&) = delete;

    EventLoop(EventLoop&&) = delete;
    EventLoop& operator = (EventLoop&&) = delete;

    ~EventLoop() = default;

    int wait();

    // Keep the closure and its descriptor alive while registered and during dispatch.
    void add_callback(Closure& closure);

    void add_periodic_task(int seconds,
                           std::uint64_t nanoseconds,
                           Closure closure
    );

    int del_callback(Closure& closure);

    int rearm_callback_read(Closure& closure);

    int rearm_callback_write(Closure& closure);


private:
    FileD m_epoll_fd {};
    
    std::vector<epoll_event> m_events {};
    std::vector<std::unique_ptr<PeriodicTask>> m_periodic_tasks {};
    
    int m_timeout {};
    int m_status {};

};

} // namespace Network



#endif
