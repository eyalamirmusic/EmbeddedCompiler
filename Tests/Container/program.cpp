#include <cmath>
#include <iostream>
#include <thread>

int main(int argc, char**)
{
    auto root = 0.0;
    auto thread = std::thread {[&] { root = std::sqrt(1763.0 + argc); }};
    thread.join();

    std::cout << "C++ " << root << std::endl;
}
