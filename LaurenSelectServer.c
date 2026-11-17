 /* Network server for hangman game */
 /* File: hangserver.c */

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdio.h>
#include <syslog.h>
#include <signal.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/select.h>

 int maxlives = 12;
 char *word [] = {
 # include "words"
 };
 # define NUM_OF_WORDS (sizeof (word) / sizeof (word [0]))
 # define MAXLEN 80 /* Maximum size in the world of Any string */
 # define HANGMAN_TCP_PORT 1066

// Store the information for each connected player
typedef struct
{
    int socket;
    const char *whole_word;
    char part_word[MAXLEN];
    int lives;
    int active;
    char guessed_letters[27];
    int guess_count;
} GameState;

// Start a new Hangman game for one player
void start_game(GameState *game, int client_socket)
{
    game->socket = client_socket;
    game->whole_word = word[rand() % NUM_OF_WORDS];
    game->lives = maxlives;
    game->active = 1;
    game->guess_count = 0;
    game->guessed_letters[0] = '\0';

    int length = strlen(game->whole_word);

    for (int i = 0; i < length; i++)
    {
        game->part_word[i] = '-';
    }

    game->part_word[length] = '\0';

    char message[MAXLEN * 2];

    snprintf(message, sizeof(message),
             "Playing hangman:\n%s %d\n",
             game->part_word, game->lives);

    send(client_socket, message, strlen(message), 0);
}

// Process one guess for an individual player
void process_guess(GameState *game, char guess)
{
    char message[256];
    int found = 0;

    if (!game->active)
        return;

    // Only accept letters
    if (!((guess >= 'a' && guess <= 'z') ||
          (guess >= 'A' && guess <= 'Z')))
    {
        const char *invalid = "Invalid guess! Enter one letter (a-z).\n";
        send(game->socket, invalid, strlen(invalid), 0);
        return;
    }

    // Convert uppercase letters to lowercase
    if (guess >= 'A' && guess <= 'Z')
        guess = guess - 'A' + 'a';

    // Check for repeated guesses
    if (strchr(game->guessed_letters, guess) != NULL)
    {
        snprintf(message, sizeof(message),
                 "You already tried '%c'!\nLetters tried: %s\n",
                 guess, game->guessed_letters);

        send(game->socket, message, strlen(message), 0);
        return;
    }

    // Save the new letter
    game->guessed_letters[game->guess_count++] = guess;
    game->guessed_letters[game->guess_count] = '\0';

    // Check whether the letter is in the word
    for (int i = 0; game->whole_word[i] != '\0'; i++)
    {
        if (game->whole_word[i] == guess)
        {
            game->part_word[i] = guess;
            found = 1;
        }
    }

    if (!found)
        game->lives--;

    snprintf(message, sizeof(message),
             "%s %d\nLetters tried: %s\n",
             game->part_word, game->lives,
             game->guessed_letters);

    send(game->socket, message, strlen(message), 0);

    // Player wins
    if (strcmp(game->whole_word, game->part_word) == 0)
    {
        snprintf(message, sizeof(message),
                 "\nYOU WIN! The word was: %s\n",
                 game->whole_word);

        send(game->socket, message, strlen(message), 0);
        game->active = 0;
    }
    // Player loses
    else if (game->lives <= 0)
    {
        snprintf(message, sizeof(message),
                 "\nGAME OVER! The word was: %s\n",
                 game->whole_word);

        send(game->socket, message, strlen(message), 0);
        game->active = 0;
    }
}

void play_hangman(int in, int out);

int  main (void)
 {
 	int sock, fd;
        socklen_t client_len;
	struct sockaddr_in6 server, client; 	

        // Socket sets used by select()
        fd_set current_sockets;
        fd_set ready_sockets;

	// Highest socket descriptor
	int max_fd;

	// Store each player's game state
	GameState games[FD_SETSIZE] = {0};

	// Used to check select() results
        int result;

 	srand ((int) time ((long *) 0)); /* randomize the seed */

 	sock = socket (AF_INET6, SOCK_STREAM, 0);//0 or IPPROTO_TCP
 	if (sock <0) { //This error checking is the code Stevens wraps in his Socket Function etc
 		perror ("creating stream socket");
 		exit (1);
 	}
	memset(&server, 0, sizeof(server));
	
	server.sin6_family = AF_INET6;
	server.sin6_addr = in6addr_any;
	server.sin6_port = htons(HANGMAN_TCP_PORT);
	
	int no = 0;

	if (setsockopt(sock, IPPROTO_IPV6, IPV6_V6ONLY,
	               &no, sizeof(no)) < 0)
	{
	    perror("setsockopt IPV6_V6ONLY");
	    close(sock);
	    return 1;
	}

 	if (bind(sock, (struct sockaddr *) & server, sizeof(server)) <0) {
 		perror ("binding socket");
	 	exit (2);
 	}

 	listen (sock, 5);
	// Clear the socket set
	FD_ZERO(&current_sockets);

	// Add the listening socket
	FD_SET(sock, &current_sockets);

	// The listening socket is currently the highest descriptor
	max_fd = sock;

	while (1)
{
    // Copy the sockets we want to monitor
    ready_sockets = current_sockets;

    result = select(max_fd + 1, &ready_sockets,
                    NULL, NULL, NULL);

    if (result < 0)
    {
        if (errno == EINTR)
            continue;

        perror("select failed");
        break;
    }

    // Check which sockets have activity
    for (fd = 0; fd <= max_fd; fd++)
    {
        if (!FD_ISSET(fd, &ready_sockets))
            continue;

        if (fd == sock)
        {
            // A new player is connecting
            client_len = sizeof(client);

            int new_client = accept(sock,
                                    (struct sockaddr *)&client,
                                    &client_len);

            if (new_client < 0)
            {
                perror("accept failed");
                continue;
            }

            if (new_client >= FD_SETSIZE)
            {
                close(new_client);
                continue;
            }

            printf("Player connected: %d\n", new_client);

            // Start a separate game for this player
            start_game(&games[new_client], new_client);

            FD_SET(new_client, &current_sockets);

            if (new_client > max_fd)
                max_fd = new_client;
        }
        else
        {
            // An existing player has sent data
            char buffer[MAXLEN];

            ssize_t bytes = recv(fd, buffer,
                                 sizeof(buffer) - 1, 0);

            if (bytes <= 0)
            {
                printf("Player disconnected: %d\n", fd);

                close(fd);
                FD_CLR(fd, &current_sockets);
                games[fd].active = 0;
            }
            else
            {
                buffer[bytes] = '\0';

                // Process the player's guess
                process_guess(&games[fd], buffer[0]);
            }
        }
    }
}
 }

 /* ---------------- Play_hangman () ---------------------*/

void play_hangman(int in, int out)
 {
 	char * whole_word, part_word [MAXLEN],
 	guess[MAXLEN], outbuf [MAXLEN];

 	int lives = maxlives;
 	int game_state = 'I';//I = Incomplete
 	int i, good_guess, word_length;
 	char hostname[MAXLEN];

 	gethostname (hostname, MAXLEN);
        snprintf(outbuf, sizeof(outbuf),
         "Playing hangman on host %s:\n\n", hostname);
 	write(out, outbuf, strlen (outbuf));

 	/* Pick a word at random from the list */
 	whole_word = word[rand() % NUM_OF_WORDS];
 	word_length = strlen(whole_word);
 	syslog (LOG_USER | LOG_INFO, "server chose hangman word %s", whole_word);

 	/* No letters are guessed Initially */
 	for (i = 0; i <word_length; i++)
 		part_word[i]='-';
 	
	part_word[i] = '\0';

 	sprintf (outbuf, "%s %d \n", part_word, lives);
 	write (out, outbuf, strlen(outbuf));

 	while (game_state == 'I')
 	/* Get a letter from player guess */
 	{
        ssize_t bytes_read;

        do {
             bytes_read = read(in, guess, sizeof(guess) - 1);
           }
           while (bytes_read < 0 && errno == EINTR);

        if (bytes_read <= 0) {
           return;
        }

        guess[bytes_read] = '\0';
 	good_guess = 0;
 	for (i = 0; i <word_length; i++) {
 		if (guess [0] == whole_word [i]) {
 		good_guess = 1;
 		part_word [i] = whole_word [i];
 		}
 	}
 	if (! good_guess) lives--;
 	if (strcmp (whole_word, part_word) == 0)
 		game_state = 'W'; /* W ==> User Won */
 	else if (lives == 0) {
 		game_state = 'L'; /* L ==> User Lost */
 		strcpy (part_word, whole_word); /* User Show the word */
 	}
 	sprintf (outbuf, "%s %d \n", part_word, lives);
 	write (out, outbuf, strlen (outbuf));
 	}
 }
