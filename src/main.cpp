#include "kv/application.h"

#include <iostream>

int main() {
    kv::Application application;
    return application.run(std::cin, std::cout);
}
