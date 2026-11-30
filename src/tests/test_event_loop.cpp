#include <cstdio>
#include <exception>
#include <stdexcept>
#include "../event_loop.hpp"

void test_invalid_arguments(int max_events, int timeout){
    try{
        Network::EventLoop loop(max_events, timeout);
    }
    catch(const std::invalid_argument&){
        return;
    }

    throw std::runtime_error("Expected std::invalid_argument");
}
int main(){
    try{
        Network::EventLoop negative_wait {64, -1};
        Network::EventLoop no_wait {1, 0};

        test_invalid_arguments(0,0);
        test_invalid_arguments(1, -2);
    }
    catch(const std::exception &error){
        std::fprintf(
                stderr,
                "%s\n",
                error.what()
        );

        return 1;
    }

    return 0;
}
