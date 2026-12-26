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

void serve_worker(int fd, int id, JobQueue &queue, std::vector<long long> &results)
{
    std::cout << "Worker " << id << " started.\n";
    job current{};
    while (queue.pop(current))
    {
        std::string message = std::to_string(current.id) + " " + std::to_string(current.n);
        if (!send_msg(fd, message))
        {
            std::cerr << "Worker " << id << " faild to send a job.\n";
            break;
        }
        std::string reply;
        if (!recv_msg(fd, reply))
        {
            std::cerr << "Worker " << id
                      << ": Failed to receive job "
                      << current.id << '\n';
            break;
        }
        // Receive
        long long result{};
        int received_id{};
        std::string extra;
        std::istringstream iss(reply);
        if (!(iss >> received_id >> result) || (iss >> extra))
        {
            std::cerr << "Worker " << id
                      << ": Invalid response for job "

                      << current.id << '\n';
            break;
        }
        if (!(current.id == received_id))
        {
            std::cerr << "Mismatch in job id.\n";
            break;
        }
        if (result < 0)
        {
            std::cerr << "Worker " << id
                      << ": Invalid result for job "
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
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0)
    {
        perror("socket");
        close(server_fd);
        return 1;
    }
    sockaddr_in addr{};
    addr.sin_port = htons(5000);
    addr.sin_family = AF_INET;
    if (inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr) != 1)
    {
        std::cerr << "Invalid IP address.\n";
        close(server_fd);
        return 1;
    }
    int opt = 1;

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0)
    {
        perror("setsockopt");
        close(server_fd);
        return 1;
    }

    if (bind(server_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        close(server_fd);
        return 1;
    }
    if (listen(server_fd, 12) < 0)
    {
        perror("listen");
        close(server_fd);
        return 1;
    }

    JobQueue queue;
    for (int i = 1; i <= 12; i++)
    {
        job j;
        j.id = i;
        j.n = 50000LL * i;
        j.index = i - 1;
        if (!queue.push(j))
        {
            std::cerr << "Faild to push a job.\n";
            close(server_fd);
            return 1;
        }
    }
    queue.close();
    std::vector<long long> results(12, -1);
    std::vector<std::thread> threads;

    const int worker_count = 3;
    for (int i = 1; i <= worker_count; i++)
    {
        int worker_fd = accept(server_fd, nullptr, nullptr);

        if (worker_fd < 0)
        {
            perror("accept");
            continue;
        }

        threads.emplace_back(
            serve_worker,
            worker_fd,
            i,
            std::ref(queue),
            std::ref(results));
    }
    for (auto &t : threads)
    {
        t.join();
    }
    for (int i = 0; i < 12; i++)
    {
        if (results[i] == -1)
        {
            std::cout << "Job " << i + 1 << ": FAILED\n";
        }
        else
        {
            std::cout << "Job " << i + 1
                      << ": " << results[i] << '\n';
        }
    }

    close(server_fd);
    return 0;
}