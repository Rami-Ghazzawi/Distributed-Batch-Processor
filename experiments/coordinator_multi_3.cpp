#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <netinet/in.h>
#include <cerrno>
#include <string>
#include <sstream>
#include <vector>
#include <thread>

// Handle one connected Worker
void serve_worker(int fd, int worker_number)
{
    // Build the complete log message
    std::ostringstream line;
    line << "Worker " << worker_number << " connected..\n";

    // Print the message
    std::cout << line.str();
    close(fd);
}

int main(int argc, char *argv[])
{
    // 1. Validate command-line arguments

    if (argc != 2)
    {
        std::cerr << "Usage: ./coordinator_multi <N>\n";
        return 1;
    }

    // 2. Parse N

    int n{};

    try
    {
        std::size_t pos = 0;

        n = std::stoi(argv[1], &pos);

        if (pos != std::string(argv[1]).size())
        {
            std::cerr << "Invalid number of workers.\n";
            return 1;
        }
    }
    catch (const std::exception &)
    {
        std::cerr << "Invalid number of workers.\n";
        return 1;
    }

    // 3. Validate N

    if (n <= 0 || n > 64)
    {
        std::cerr << "N must be between 1 and 64.\n";
        return 1;
    }

    // 4. Create TCP socket

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0)
    {
        perror("socket");
        return 1;
    }

    // 5. Configure server address

    sockaddr_in server_addr{};

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(5000);

    if (inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr) != 1)
    {
        std::cerr << "Invalid IP address.\n";
        close(server_fd);
        return 1;
    }

    // 6. Allow port reuse

    int opt = 1;

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0)
    {
        perror("setsockopt");
        close(server_fd);
        return 1;
    }

    // 7. Bind socket to address and port

    if (bind(server_fd, (sockaddr *)&server_addr,
             sizeof(server_addr)) < 0)
    {
        perror("bind");
        close(server_fd);
        return 1;
    }

    // 8. Start listening

    if (listen(server_fd, 5) < 0)
    {
        perror("listen");
        close(server_fd);
        return 1;
    }

    std::cout << "Coordinator listening on port 5000...\n";

    // 9. Create a vector to store threads

    std::vector<std::thread> threads;

    // 10. Accept N workers

    for (int i = 1; i <= n; i++)
    {
        int fd = accept(server_fd, nullptr, nullptr);

        if (fd < 0)
        {
            perror("accept");
            break;
        }

        threads.emplace_back(serve_worker, fd, i);
    }

    // 11. Wait for all threads to finish

    for (std::thread &t : threads)
    {
        t.join();
    }

    // 12. Close listening socket

    close(server_fd);

    return 0;
}