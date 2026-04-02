#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <arpa/inet.h>
#include <pthread.h>

#define DEFAULT_SERVER_IP "127.0.0.1"
#define DEFAULT_SERVER_PORT 8080
#define BUFFER_SIZE 1024

typedef struct {
    int id;
    char pseudo[12];
    char password[12];
} User;

typedef struct {
    char destinataire[12];
    char source[12];
    char message[1024];
} Message;

// Structure pour passer l'argument au thread
typedef struct {
    int client_socket;
    struct sockaddr_in client_addr;
    User user;
} client_info;

void *receive_messages(void *socket_desc) {
    int sock = *(int *)socket_desc;
    char buffer[BUFFER_SIZE];
    Message message;

    while (1) {
        if (recv(sock, &message, sizeof(Message), 0) <= 0) {
            perror("Échec de la réception du message");
            close(sock);
            pthread_exit(NULL);
        }

        if (strcmp(message.message, "") == 0) {
            printf("\n\n\n Aucune message reçu \n\n\n");
        } else {
            printf("\n Message reçu de %s : %s\n", message.source, message.message);
        }
    }

    close(sock);
    pthread_exit(NULL);
}

// Fonction message
void sendMessage(int sock, User user) {
    // char message[BUFFER_SIZE];
    Message message;
    strcpy(message.source, user.pseudo);
    // Envoyer des messages au serveur
    while (1) {

        int code = 4;
        int nbUsers;
        client_info clients;

        // Envoyer le code du message (indicateur de type de message)
        if (send(sock, &code, sizeof(int), 0) < 0) {
            perror("Erreur lors de l'envoi du code");
            close(sock);
            return;
        }
        printf("En attente de la liste des utilisateurs connectés...\n");
        recv(sock, &nbUsers, sizeof(int), 0);
        printf("Nombre d'utilisateurs connectés : %d \n", nbUsers);

        // Affichage clients connectés
        recv(sock, &clients, sizeof(client_info), 0);
        for(int i = 0; i < nbUsers; i++) {
            printf("Pseudo : %s\n", clients.user.pseudo);
        }
        
        // // Demander et récupérer le pseudo du destinataire
        printf("\n Entrez le pseudo du destinataire : ");
        scanf("%11s", message.destinataire); // Limiter la taille à 49 pour éviter le dépassement de tampon
        getchar(); // Nettoyer le tampon d'entrée après le scanf

        // Demander et récupérer le message
        printf("\n Entrez votre message (private): ");
        fgets(message.message, sizeof(message.message), stdin);
        
        // Supprimer le caractère de nouvelle ligne '\n' si présent à la fin du message
        size_t len = strlen(message.message);
        if (len > 0 && message.message[len - 1] == '\n') {
            message.message[len - 1] = '\0';
        }

        if (send(sock, &message, sizeof(message), 0) < 0) {
            perror("Erreur lors de l'envoi du message");
            close(sock);
            return;
        }

        if (strcmp(message.message, "exit") == 0) {
            break;
        }
    }
}

void send_broadcast(int sock, User user) {
    // char message[BUFFER_SIZE];
    Message message;
    client_info clients;
    int nbUsers;

    strcpy(message.source, user.pseudo);
    // Envoyer des messages au serveur
    while (1) {

        // Demander et récupérer le message
        printf("\n Entrez votre message (broad): \n");
        fgets(message.message, sizeof(message.message), stdin);
        
        // Supprimer le caractère de nouvelle ligne '\n' si présent à la fin du message
        size_t len = strlen(message.message);
        if (len > 0 && message.message[len - 1] == '\n') {
            message.message[len - 1] = '\0';
        }
        
        if (strcmp(message.message, "") == 0) {

        } else {
            if (strcmp(message.message, "exit") == 0) {
                break;
            }
            // Envoyer le code du message (indicateur de type de message)
            int code = 3;
            if (send(sock, &code, sizeof(int), 0) < 0) {
                perror("Erreur lors de l'envoi du code");
                close(sock);
                return;
            }
            if (send(sock, &message, sizeof(message), 0) < 0) {
                perror("Erreur lors de l'envoi du message");
                close(sock);
                return;
            }
        }
    }
}

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s [server_ip] [port]\n", prog);
    fprintf(stderr, "  server_ip: adresse IPv4 (ex: 192.168.1.10)\n");
    fprintf(stderr, "  port:      1..65535 (ex: 8080)\n");
    fprintf(stderr, "Exemples:\n");
    fprintf(stderr, "  %s\n", prog);
    fprintf(stderr, "  %s 192.168.1.10 8080\n", prog);
}

int main(int argc, char *argv[]) {
    int sock;
    struct sockaddr_in server_addr;
    char message[BUFFER_SIZE];
    pthread_t recv_thread;

    const char *server_ip = DEFAULT_SERVER_IP;
    int server_port = DEFAULT_SERVER_PORT;

    if (argc >= 2) {
        if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        server_ip = argv[1];
    }

    if (argc >= 3) {
        errno = 0;
        char *endptr = NULL;
        long parsed = strtol(argv[2], &endptr, 10);
        if (errno != 0 || endptr == argv[2] || *endptr != '\0' || parsed < 1 || parsed > 65535) {
            fprintf(stderr, "Port invalide: %s\n", argv[2]);
            print_usage(argv[0]);
            return 2;
        }
        server_port = (int)parsed;
    }

    if (argc > 3) {
        print_usage(argv[0]);
        return 2;
    }

    // Créer un socket client
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("Erreur de création de socket");
        exit(EXIT_FAILURE);
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((uint16_t)server_port);
    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1) {
        fprintf(stderr, "IP serveur invalide: %s\n", server_ip);
        print_usage(argv[0]);
        close(sock);
        return 2;
    }

    // Se connecter au serveur
    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("Erreur de connexion au serveur");
        close(sock);
        exit(EXIT_FAILURE);
    }

    // Menu Connexion
    User user;
    char buffer[BUFFER_SIZE];
    int choix;
    int connexion = 0;
    int code2;
    do {
        printf("\n\n\n MENU \n\n 1 : Login \n 2 : Sign up \n 3 : Exit \n");
        scanf("%d", &choix);

        switch(choix) {
            case 1 :
                printf("\n\nTentative de connexion...\n");
                // Demander les informations de l'utilisateur
                printf("Entrez votre pseudo : ");
                scanf("%11s", user.pseudo);
                printf("Entrez votre mot de passe : ");
                scanf("%11s", user.password);
                user.id = 1; 
                send(sock, &choix, sizeof(int), 0);
                send(sock, &user, sizeof(User), 0);
                // connexion = 1; 
                sleep(1);
                recv(sock, buffer, sizeof(buffer), 0);
                printf("\n %s\n", buffer);

                if (strcmp(buffer, "\n\n Connexion réussie. Vous êtes maintenant connecté et prêt à envoyer des messages !\n\n\n") == 0) {
                int choix2;
                do {
                    printf("\n\n\n MENU \n\n 1 : Envoyer un message en brodcast \n 2 : Envoyer un message privé \n 3 : Déconnexion \n");
                    scanf("%d", &choix2);

                    // Créer un thread pour recevoir les messages du serveur
                    if (pthread_create(&recv_thread, NULL, receive_messages, (void *)&sock) != 0) {
                        perror("Erreur de création du thread");
                        close(sock);
                        exit(EXIT_FAILURE);
                    }

                    switch(choix2) {
                        case 1 :
                            send_broadcast(sock, user);
                            pthread_join(recv_thread, NULL);
                            break;
                        case 2 :
                            sendMessage(sock, user);
                            break;
                        case 3 :
                            // Déconnexion
                            code2 = 5;
                            send(sock, &code2, sizeof(int), 0);
                            exit(0);
                            break;
                        default :
                            printf("\n\n\n Entrer invalide. Veuillez choisir un chiffre compris entre 1 et 3. \n\n");
                    }
                } while(choix != 3);
                }
                break;
            case 2 :
                printf("\n\nEnregistrement...\n");
                // Demander les informations de l'utilisateur
                printf("Entrez votre pseudo : ");
                scanf("%11s", user.pseudo);
                printf("Entrez votre mot de passe : ");
                scanf("%11s", user.password);
                user.id = 1; 
                send(sock, &choix, sizeof(int), 0);
                send(sock, &user, sizeof(User), 0);
                break;
            case 3 : 
                send(sock, &choix, sizeof(int), 0);
                // Quitter l'application
                exit(0);
                break;
            default :
                printf("\nEntrée invalide. Veuillez choisir un chiffre compris entre 1 et 3.\n");
        }
    } while (choix != 3);

    return 0;
}
