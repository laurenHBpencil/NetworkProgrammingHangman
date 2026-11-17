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
#include <sys/wait.h>

 int maxlives = 12;
 char *word [] = {
 # include "words"
 };
 # define NUM_OF_WORDS (sizeof (word) / sizeof (word [0]))
 # define MAXLEN 80 /* Maximum size in the world of Any string */
 # define HANGMAN_TCP_PORT 1066

void play_hangman(int in, int out);

void handle_sigchld(int sig)
{
    (void)sig;

    int saved_errno = errno;

    while (waitpid(-1, NULL, WNOHANG) > 0)
    {
        // Collect finished child processes
    }

    errno = saved_errno;
}


int main(void)
{
    int sock, fd;
    socklen_t client_len;
    struct sockaddr_in6 server, client;
    pid_t pid;

    // Set up child process cleanup
    struct sigaction sa = {0};

    sa.sa_handler = handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;

    if (sigaction(SIGCHLD, &sa, NULL) == -1)
    {
        perror("sigaction");
        return 1;
    }

    srand((int) time((long *) 0));

	sock = socket(AF_INET6, SOCK_STREAM, 0);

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

 	while (1) {
 		client_len = sizeof (client);
 		if ((fd = accept (sock, (struct sockaddr *) &client, &client_len)) <0) {
 			perror ("accepting connection");
 			exit (3);
 		}
 		pid = fork();

if (pid < 0)
{
    perror("fork failed");
    close(fd);
    continue;
}

if (pid == 0)
{
    // Child process handles the player
    printf("Child process %d handling player\n", (int)getpid());

    close(sock);

    play_hangman(fd, fd);

    close(fd);
    _exit(0);
}
else
{
    // Parent process continues accepting players
    printf("Player connected. Child PID: %d\n", (int)pid);

    close(fd);
}
 	}
 }

 /* ---------------- Play_hangman () ---------------------*/

void play_hangman(int in, int out)
 {
 	char *whole_word;
        char part_word[MAXLEN];
        char guess[MAXLEN];
        char outbuf[MAXLEN * 2];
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

 	snprintf(outbuf, sizeof(outbuf), "%s %d\n", part_word, lives);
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
