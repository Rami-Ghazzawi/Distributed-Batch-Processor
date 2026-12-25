#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <netinet/in.h>

#include <string>
#include <sstream>
#include <vector>
#include <thread>
#include <functional>

#include "protocol.hpp"
#include "compute.hpp"
#include "jobqueue.hpp"

/*
serve_worker() purpose is to:
1. Take a job from the queue
2. Send it to a worker
3. Waits for the response, and check the response.
4. Store the result (response).
*/

void serve_worker(int fd, int id, JobQueue &queue, std::vector<long long> &results)
{
    std::cout << "Worker " << id << " started.\n";
    job current;
    while (queue.pop(current))
    {
        std::string message = std::to_string(current.id) + " " + std::to_string(current.n);
        if (!send_msg(fd, message))
        {
            std::cerr << "Worker " << id << ": Faild to send a job " << current.id << std::endl;
            break;
        }
        // Receive results:
        std::string reply;
        if (!recv_msg(fd, reply))
        {
            std::cerr << "Worker " << id
                      << ": Failed to receive job "
                      << current.id << '\n';
            break;
        }
        int received_id{};
        long long result{};
        std::string extra;
        std::istringstream iss(reply);
        if (!(iss >> received_id >> result) || (iss >> extra))
        {
            std::cerr << "Worker " << id
                      << ": Invalid response for job "

                      << current.id << '\n';
            break;
        }
        results[current.index] = result;

        std::cout << "Worker " << id
                  << " completed job " << current.id
                  << " | Result: " << result << '\n';
    }
    close(fd);

    std::cout << "Worker " << id
              << " disconnected.\n";
}

int main()
{
}