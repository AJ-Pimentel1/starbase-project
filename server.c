#include "server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>

int create_server_socket(const char *port) {

    struct addrinfo hints;
    struct addrinfo *server_info;

    // Initialize the hints structure
    memset(&hints, 0, sizeof(hints));
     // this tells the OS we aren't restricting ourself to IPv4 or IPv6. 
    hints.ai_family = AF_UNSPEC;
    // specifies TCP rather than UDP
    hints.ai_socktype = SOCK_STREAM;
    // 
    hints.ai_flags = AI_PASSIVE;

    // Resolve the address information
    int status = getaddrinfo(NULL, port, &hints, &server_info);

    if (status != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
        return -1;
    }

    int server_fd = -1;

    // Try each available address
    for (struct addrinfo *p = server_info; p != NULL; p = p->ai_next) {
        // socket() is what actually creates teh socket. The returned integer is a file descriptor. 
        server_fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);

        if (server_fd == -1) {
            continue;
        }

        // Allow the port to be reused after restarting the server
        int yes = 1;

        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

        // Assign the address and port to the socket
        if (bind(server_fd, p->ai_addr, p->ai_addrlen) == -1) {
            close(server_fd);
            server_fd = -1;
            continue;
        }

        // Mark the socket as ready to accept connections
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