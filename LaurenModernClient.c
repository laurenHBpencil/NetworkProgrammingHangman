/* Hangclient.c - Client for hangman server.  */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <errno.h>

#define PORT "1066"
#define BUFFER_SIZE 1024

int main(int argc, char *argv[])
{
    const char *hostname = "localhost";

    if (argc > 1)
        hostname = argv[1];

    struct addrinfo hints;
    struct addrinfo *addresses;
    struct addrinfo *p;

    int sock = -1;
    int result;

    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    result = getaddrinfo(hostname, PORT, &hints, &addresses);

    if (result != 0)
    {
        fprintf(stderr, "getaddrinfo: %s\n",
                gai_strerror(result));
        return 1;
    }

    // Try each returned IPv4 or IPv6 address
    for (p = addresses; p != NULL; p = p->ai_next)
    {
        sock = socket(p->ai_family,
                      p->ai_socktype,
                      p->ai_protocol);

        if (sock < 0)
            continue;

        if (connect(sock, p->ai_addr, p->ai_addrlen) == 0)
            break;

        close(sock);
        sock = -1;
    }

    freeaddrinfo(addresses);

    if (sock < 0)
    {
        fprintf(stderr, "Unable to connect to %s\n",
                hostname);
        return 1;
    }

    printf("Connected to server %s\n", hostname);
    printf("Enter one letter per guess.\n");

    fd_set read_fds;
    char buffer[BUFFER_SIZE];
    int stdin_active = 1;

    while (1)
    {
        FD_ZERO(&read_fds);

        // Monitor the server socket
        FD_SET(sock, &read_fds);

        // Monitor keyboard input while available
        if (stdin_active)
            FD_SET(STDIN_FILENO, &read_fds);

        int max_fd = sock > STDIN_FILENO
                     ? sock : STDIN_FILENO;

        result = select(max_fd + 1,
                        &read_fds,
                        NULL,
                        NULL,
                        NULL);

        if (result < 0)
        {
            if (errno == EINTR)
                continue;

            perror("select");
            break;
        }

        // Receive messages from the server
        if (FD_ISSET(sock, &read_fds))
        {
            ssize_t bytes = recv(sock,
                                 buffer,
                                 sizeof(buffer),
                                 0);

            if (bytes == 0)
            {
                printf("\nServer disconnected.\n");
                break;
            }

            if (bytes < 0)
            {
                perror("recv");
                break;
            }

            fwrite(buffer, 1, (size_t)bytes, stdout);
            fflush(stdout);
        }

        // Read a guess from the keyboard
        if (stdin_active &&
            FD_ISSET(STDIN_FILENO, &read_fds))
        {
            if (fgets(buffer, sizeof(buffer), stdin) == NULL)
            {
                stdin_active = 0;
                shutdown(sock, SHUT_WR);
                continue;
            }
// Only accept a single letter followed by Enter
if (strlen(buffer) != 2 || buffer[1] != '\n')
{
    printf("Invalid input! Please enter exactly one letter.\n");
    continue;
}

char guess = buffer[0];

// Reject numbers and symbols
if (!((guess >= 'a' && guess <= 'z') ||
      (guess >= 'A' && guess <= 'Z')))
{
    printf("Invalid input! Letters only (a-z).\n");
    continue;
}

// Convert uppercase letters to lowercase
if (guess >= 'A' && guess <= 'Z')
{
    guess = guess - 'A' + 'a';
}

// Send the valid guess to the server
ssize_t sent = send(sock, &guess, 1, MSG_NOSIGNAL);

if (sent < 0)
{
    perror("send");
    break;
}

}
    }

    close(sock);

    return 0;
}
