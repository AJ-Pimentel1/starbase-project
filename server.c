#include "server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>

int create_server_socket(const char *port) {
    // buiding an address struct by hand is messy because IPv4 and IPv6 use 
    // very different structs. getaddrinfo builds the for us
    // we give it a hints struct that describes what we want. 
    struct addrinfo hints;
    struct addrinfo *server_info;

    // Initialize the hints structure. any field not set menas "no preference"
    memset(&hints, 0, sizeof(hints));
     // this tells the OS we aren't restricting ourself to IPv4 or IPv6. 
    hints.ai_family = AF_UNSPEC;
    // specifies TCP rather than UDP
    hints.ai_socktype = SOCK_STREAM;
    // 
    hints.ai_flags = AI_PASSIVE;

    // Resolve the address information. We can think of a TCP server like a business phone line
    // this function looks up which number to use
    int status = getaddrinfo(NULL, port, &hints, &server_info);

    if (status != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
        return -1;
    }

    int server_fd = -1;

    // Try each available address
    for (struct addrinfo *p = server_info; p != NULL; p = p->ai_next) {
        // socket() is what actually creates teh socket. The returned integer is a file descriptor. 
        // socket() essentially "gets a phone"
        server_fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);

        if (server_fd == -1) {
            continue;
        }

        // Allow the port to be reused after restarting the server
        int yes = 1;

        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

        // Assign the address and port to the socket. think of this as assigning a phone number
        if (bind(server_fd, p->ai_addr, p->ai_addrlen) == -1) {
            close(server_fd);
            server_fd = -1;
            continue;
        }

        // Mark the socket as ready to accept connections. 
        // listen turns the ringer on
        if (listen(server_fd, 10) == -1) {
            close(server_fd);
            server_fd = -1;
            continue;
        }

        break;
    }

    freeaddrinfo(server_info);

    return server_fd;
}

int accept_client(int server_fd) {

    struct sockaddr_storage client_addr;
    socklen_t addr_size = sizeof(client_addr);
    // accept takes three arguments 1) the listening socket (server_fd) in our case, &client_addr (where clients info is stored) and &addr_size which is the size of that addresses structure. 
    // accept() is essentially picking up when the phone rings. 
    int client_fd = accept(
        server_fd,
        //casting our storage pointer to that expected data type. 
        (struct sockaddr *)&client_addr,
        &addr_size
    );

    if (client_fd == -1) {
        perror("accept");
        return -1;
    }

    printf("Client connected!\n");

    return client_fd;
}

ssize_t recv_all(int socket_fd, void *buffer, size_t length) {

    size_t total_received = 0;

    while (total_received < length) {

        ssize_t bytes_received = recv(
            socket_fd,
            (char *)buffer + total_received,
            length - total_received,
            0
        );

        if (bytes_received <= 0) {
            return bytes_received;
        }

        total_received += bytes_received;
    }

    return (ssize_t)total_received;
}
// almost identical to recv_all but recv() pulles bytes from the socket, whereas send() pushes bytes into the socket. 
ssize_t send_all(int socket_fd, const void *buffer, size_t length) {
    size_t total_sent = 0;

    while (total_sent < length) {
        ssize_t bytes_sent = send(
            socket_fd,
            (const char *)buffer + total_sent,
            length - total_sent,
            0
        );

        if (bytes_sent <= 0) {
            return bytes_sent;
        }

        total_sent += (size_t)bytes_sent;
    }

    return (ssize_t)total_sent;
}

