#include <iostream>

#include "service/service_worker.h"

int main() { return leadline::service::runServiceWorker(std::cin, std::cout); }
