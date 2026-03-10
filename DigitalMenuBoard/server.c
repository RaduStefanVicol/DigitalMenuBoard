#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <pthread.h>
#include <openssl/sha.h>

/* portul folosit */
#define PORT 2908
#define BUF_SIZE 1024

/* codul de eroare returnat de anumite apeluri */
extern int errno;

char file_name[BUF_SIZE] = "menu.txt";
const char *specialUserName = "admin";
const char *specialPasswordHash =
    "03ac674216f3e15c761ee1a5e255f067953623c8b388b4459e13f978d7c846f4";

typedef struct thData
{
    int idThread; // id-ul thread-ului tinut in evidenta de acest program
    int cl;       // descriptorul intors de accept
    int isLoggedIn;
} thData;

static void *treat(void *);                              /* functia executata de fiecare thread ce realizeaza comunicarea cu clientii */
void raspunde(void *);                                   // functie toate comenzile
void password_hashing(const char *str, char output[65]); // sha256 hashin -lcrypto
void show_menu(thData *tdL, char *reply);
void add_food(thData *tdL, char *foodEntry, char *reply);
void remove_food(thData *tdL, char *foodEntry, char *reply);
void set_menu_file(thData *tdL, char *newFile, char *reply);
void change_price(thData *tdL, char *args, char *reply);

int main()
{
    struct sockaddr_in server; // structura folosita de server
    struct sockaddr_in from;
    // int nr;		//mesajul primit de trimis la client
    int sd; // descriptorul de socket
    // int pid;
    pthread_t th[100]; // Identificatorii thread-urilor care se vor crea
    int i = 0;

    /* crearea unui socket */
    if ((sd = socket(AF_INET, SOCK_STREAM, 0)) == -1)
    {
        perror("[server]Eroare la socket().\n");
        return errno;
    }
    /* utilizarea optiunii SO_REUSEADDR */
    int on = 1;
    setsockopt(sd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));

    /* pregatirea structurilor de date */
    bzero(&server, sizeof(server));
    bzero(&from, sizeof(from));

    /* umplem structura folosita de server */
    /* stabilirea familiei de socket-uri */
    server.sin_family = AF_INET;
    /* acceptam orice adresa */
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    /* utilizam un port utilizator */
    server.sin_port = htons(PORT);

    /* atasam socketul */
    if (bind(sd, (struct sockaddr *)&server, sizeof(struct sockaddr)) == -1)
    {
        perror("[server]Eroare la bind().\n");
        return errno;
    }

    /* punem serverul sa asculte daca vin clienti sa se conecteze */
    if (listen(sd, 2) == -1)
    {
        perror("[server]Eroare la listen().\n");
        return errno;
    }
    /* servim in mod concurent clientii...folosind thread-uri */
    while (1)
    {
        int client;
        thData *td; // parametru functia executata de thread
        socklen_t length = sizeof(from);

        printf("[server]Asteptam la portul %d...\n", PORT);
        fflush(stdout);

        // client= malloc(sizeof(int));
        /* acceptam un client (stare blocanta pina la realizarea conexiunii) */
        if ((client = accept(sd, (struct sockaddr *)&from, &length)) < 0)
        {
            perror("[server]Eroare la accept().\n");
            continue;
        }
        /* s-a realizat conexiunea, se astepta mesajul */

        // int idThread; //id-ul threadului
        // int cl; //descriptorul intors de accept

        td = (struct thData *)malloc(sizeof(struct thData));
        td->idThread = i++;
        td->cl = client;
        td->isLoggedIn = 0;
        pthread_create(&th[i], NULL, &treat, td);

    } // while
};

static void *treat(void *arg)
{
    struct thData tdL;
    tdL = *((struct thData *)arg);
    printf("[thread]- %d - Asteptam mesajul...\n", tdL.idThread);
    fflush(stdout);
    pthread_detach(pthread_self());
    raspunde((struct thData *)arg);
    free(arg);
    close(tdL.cl);
    return (NULL);
};

/*

!!!!

Recunoastere cateva comenzi si trimis inapoi comanda inexistenta : comanda
Gen doar strcat comanda (strcat inexistenta daca e) + comanda in raspunse

!!!!


*/

void raspunde(void *arg)
{
    thData *tdL = (thData *)arg;

    char buf[BUF_SIZE];
    char reply[BUF_SIZE];
    int n;

    while (1)
    {

        memset(buf, 0, BUF_SIZE);
        memset(reply, 0, BUF_SIZE);


        int msg_len;
        n = read(tdL->cl, &msg_len, sizeof(int)); // citim lungimea
        if (n <= 0)
        {
            printf("[Thread %d] Clientul a inchis conexiunea sau eroare la read()\n", tdL->idThread);
            break;
        }

        if (msg_len >= BUF_SIZE)
        {
            printf("[Thread %d] Mesaj prea mare de la client\n", tdL->idThread);
            break;
        }

        n = read(tdL->cl, buf, msg_len); // citim mesajul
        if (n <= 0)
        {
            printf("[Thread %d] Eroare la read() mesaj\n", tdL->idThread);
            break;
        }

        buf[msg_len] = '\0'; // terminator >:)

        printf("[Thread %d] Comanda primita: %s\n", tdL->idThread, buf);

        FILE *fptr;

        if (strncmp(buf, "LOGIN", 5) == 0)
        {
            char buf_copy[BUF_SIZE];
            strcpy(buf_copy, buf);

            char *cmd = strtok(buf_copy, ":, ");
            char *user = strtok(NULL, ":, ");
            char *pass = strtok(NULL, ":, ");

            if (user == NULL || pass == NULL)
            {
                strcpy(reply, "ERR: Usage LOGIN <username> <password>");
            }
            else if (strcmp(user, specialUserName) == 0)
            {
                char pass_hash[65];
                password_hashing(pass, pass_hash);

                if (strcmp(pass_hash, specialPasswordHash) == 0)
                {
                    tdL->isLoggedIn = 1;
                    strcpy(reply, "OK: Logged in successfully");
                }
                else
                {
                    strcpy(reply, "ERR: Invalid username or password");
                }
            }
            else
            {
                strcpy(reply, "ERR: Invalid username or password");
            }
        }

        else if (strcmp(buf, "SHOW_MENU") == 0)
        {
            show_menu(tdL, reply);
        }
        else if (strncmp(buf, "ADD_FOOD ", 9) == 0)
        {
            add_food(tdL, buf + 9, reply);
        }
        else if (strncmp(buf, "REMOVE_FOOD ", 12) == 0)
        {
            remove_food(tdL, buf + 12, reply);
        }
        else if (strncmp(buf, "SET_MENU_FILE ", 14) == 0)
        {
            set_menu_file(tdL, buf + 14, reply);
        }
        else if (strncmp(buf, "CHANGE_PRICE ", 13) == 0)
        {
            change_price(tdL, buf + 13, reply);
        }

        else
        {
            snprintf(reply, sizeof(reply), "EROARE: Comanda inexistenta: %.994s", buf);
        }

        int resp_len = strlen(reply);
        n = write(tdL->cl, &resp_len, sizeof(int)); // trimitem lungimea
        if (n <= 0)
        {
            printf("[Thread %d] Eroare la write() lungime\n", tdL->idThread);
            break;
        }

        n = write(tdL->cl, reply, resp_len); // trimitem mesajul
        if (n <= 0)
        {
            printf("[Thread %d] Eroare la write() mesaj\n", tdL->idThread);
            break;
        }

        printf("[Thread %d] Raspuns trimis: %s\n", tdL->idThread, reply);
    } // while
}

void password_hashing(const char *str, char output[65])
{
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256((unsigned char *)str, strlen(str), hash);

    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++)
        sprintf(output + (i * 2), "%02x", hash[i]);

    output[64] = 0;
}

void show_menu(thData *tdL, char *reply)
{
    FILE *fptr = fopen(file_name, "r");
    if (!fptr)
    {
        perror("eroare citire fisier");
        strcpy(reply, "ERR: SHOW_MENU citire fisier T_T");
        return;
    }

    strcpy(reply, "OK: Comanda SHOW_MENU a fost recunoscuta.\n");

    char line[1024];
    while (fgets(line, sizeof(line), fptr))
    {
        strcat(reply, line);
    }
    fclose(fptr);
}

void add_food(thData *tdL, char *foodEntry, char *reply)
{
    if (!tdL->isLoggedIn)
    {
        strcpy(reply, "ERR: ADD_FOOD necesita LOGIN");
        return;
    }

    FILE *fptr = fopen(file_name, "a");
    if (!fptr)
    {
        perror("eroare citire fisier");
        strcpy(reply, "ERR: ADD_FOOD citire fisier T_T");
        return;
    }

    fprintf(fptr, "\n%s", foodEntry);
    snprintf(reply, BUF_SIZE, "OK: Am adaugat cu ADD_FOOD: %s", foodEntry);
    fclose(fptr);
}

void remove_food(thData *tdL, char *foodEntry, char *reply)
{
    if (!tdL->isLoggedIn)
    {
        strcpy(reply, "ERR: REMOVE_FOOD necesita LOGIN");
        return;
    }

    FILE *fptr = fopen(file_name, "r");
    if (!fptr)
    {
        perror("eroare citire fisier");
        strcpy(reply, "ERR: REMOVE_FOOD citire fisier T_T");
        return;
    }

    FILE *temp = fopen("menu.tmp", "w");
    if (!temp)
    {
        perror("eroare creare fisier temporar");
        strcpy(reply, "ERR: REMOVE_FOOD fisier temporar >W<");
        fclose(fptr);
        return;
    }

    char line[1024];
    int removed = 0;

    // Check if foodEntry includes a space (food+price) or just food
    int exactMatch = (strchr(foodEntry, ' ') != NULL);

    while (fgets(line, sizeof(line), fptr))
    {
        line[strcspn(line, "\r\n")] = 0; // remove newline

        int match = 0;
        if (exactMatch)
        {
            // remove only if full line matches
            if (strcmp(line, foodEntry) == 0)
                match = 1;
        }
        else
        {
            // remove line if first token matches foodEntry
            char lineCopy[1024];
            strcpy(lineCopy, line);
            char *lineFood = strtok(lineCopy, " ");
            if (lineFood && strcmp(lineFood, foodEntry) == 0)
                match = 1;
        }

        if (!match)
            fprintf(temp, "%s\n", line);
        else
            removed = 1;
    }

    fclose(fptr);
    fclose(temp);

    if (remove(file_name) != 0 || rename("menu.tmp", file_name) != 0)
    {
        perror("eroare actualizare menu.txt");
        strcpy(reply, "ERR: REMOVE_FOOD update failed");
    }
    else
    {
        if (removed)
            snprintf(reply, BUF_SIZE, "OK: Am sters: %s", foodEntry);
        else
            snprintf(reply, BUF_SIZE, "ERR: Nu am gasit: %s", foodEntry);
    }
}


void set_menu_file(thData *tdL, char *newFile, char *reply)
{
    if (!tdL->isLoggedIn)
    {
        strcpy(reply, "ERR: SET_MENU_FILE necesita LOGIN");
        return;
    }

    snprintf(reply, BUF_SIZE, "OK: Am modificat fisierul in: %s", newFile);
    strncpy(file_name, newFile, BUF_SIZE - 1);
    file_name[BUF_SIZE - 1] = 0;
}

void change_price(thData *tdL, char *args, char *reply)
{
    if (!tdL->isLoggedIn)
    {
        strcpy(reply, "ERR: CHANGE_PRICE necesita LOGIN");
        return;
    }
    char buf_copy[BUF_SIZE];
    strcpy(buf_copy, args);
    char *food = strtok(buf_copy, " ");
    char *newPrice = strtok(NULL, ":->,; ");

    if (!food || !newPrice)
    {
        strcpy(reply, "ERR: Usage CHANGE_PRICE <food> <new_price>");
        return;
    }

    // Remove old entry
    remove_food(tdL, food, reply);

    // Add new entry with updated price
    char newEntry[BUF_SIZE];
    snprintf(newEntry, BUF_SIZE, "%s %s", food, newPrice);
    add_food(tdL, newEntry, reply);
    snprintf(reply, BUF_SIZE, "Changed %s price to %s", food, newPrice);
}
