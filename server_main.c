#include "server.h"

#include <stdio.h>
#include <unistd.h>

int main(void) {

    int server_fd = create_server_socket("1337");

    if (server_fd == -1) {
        return 1;
    }

    printf("Server listening on port 1337...\n");

    int client_fd = accept_client(server_fd);

    if (client_fd != -1) {
        printf("Accepted client connection.\n");
        close(client_fd);
    }

    close(server_fd);

    return 0;
}