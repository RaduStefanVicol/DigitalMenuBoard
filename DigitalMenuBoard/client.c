#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <netdb.h>
#include <string.h>
#include <arpa/inet.h>

#define BUF_SIZE 1024
/* codul de eroare returnat de anumite apeluri */
extern int errno;

/* portul de conectare la server*/
int port;

int main(int argc, char *argv[])
{
  int sd;                    // descriptorul de socket
  struct sockaddr_in server; // structura folosita pentru conectare
  char buf[BUF_SIZE];        // mesajul trimis

  /* exista toate argumentele in linia de comanda? */
  if (argc != 3)
  {
    printf("Sintaxa: %s <adresa_server> <port>\n", argv[0]);
    return -1;
  }

  /* stabilim portul */
  port = atoi(argv[2]);

  /* cream socketul */
  if ((sd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
  {
    perror("Eroare la socket().\n");
    return errno;
  }

  /* umplem structura folosita pentru realizarea conexiunii cu serverul */
  /* familia socket-ului */
  server.sin_family = AF_INET;
  /* adresa IP a serverului */
  server.sin_addr.s_addr = inet_addr(argv[1]);
  /* portul de conectare */
  server.sin_port = htons(port);

  /* ne conectam la server */
  if (connect(sd, (struct sockaddr *)&server, sizeof(struct sockaddr)) == -1)
  {
    perror("[client]Eroare la connect().\n");
    return errno;
  }

  /* citirea mesajului */
  printf("[client] Introduceti comanda (SHOW_MENU / LOGIN / ADD_FOOD / REMOVE_FOOD): ");
  fflush(stdout);

  while (1)
  {

    if (!fgets(buf, BUF_SIZE, stdin))
      break;

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n')
      buf[len - 1] = '\0';

    if (strcasecmp(buf, "quit") == 0)
      break;

    printf("[client] Am citit %s\n", buf);

    int msg_len = strlen(buf);
    write(sd, &msg_len, sizeof(int)); // trimiti lungimea
    write(sd, buf, msg_len);          // trimiti mesajul

    // la citire
    int resp_len;
    read(sd, &resp_len, sizeof(int)); // primești lungimea
    read(sd, buf, resp_len);          // primești mesajul
    buf[resp_len] = '\0';

    printf("[client] Mesajul primit este:\n%s\n", buf);
  }

  close(sd);
  return 0;
}
