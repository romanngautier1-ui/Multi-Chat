#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>

#define PORT 8080
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024
#define DATA_FILE_USER "user.txt"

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

// Liste des sockets clients
client_info client_sockets[MAX_CLIENTS];
// Nombre de clients connectés
int num_clients = 0;
// Mutex pour protéger l'accès à la liste
pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Prototypes des fonctions */
void save_user_to_file(User *user);
int user_exists(const char *pseudo);
int authenticate_user(const User *user);
void handle_client_signUp(int client_socket, User *user);
void handle_message(int client_socket, Message *message);
void save_message_to_file(Message *msg);
void broadcast_message(Message *message, int sender_socket);
void retrieve_users_from_file();



// Charge les users depuis le fichier user.txt
void retrieve_users_from_file() {
    // Ouvrir le fichier en mode lecture
    FILE *file = fopen(DATA_FILE_USER, "r");
    if (file == NULL) {
        perror("Erreur lors de l'ouverture du fichier");
        return;
    }

    char line[BUFFER_SIZE];
    printf("Données des utilisateurs enregistrées :\n");
    
    // Lire le fichier ligne par ligne
    while (fgets(line, sizeof(line), file)) {
        printf("%s", line);
    }

    fclose(file);
}

void save_user_to_file(User *user) {
    // Ouvrir le fichier en mode ajout
    FILE *file = fopen(DATA_FILE_USER, "a");
    if (file == NULL) {
        perror("Erreur lors de l'ouverture du fichier");
        return;
    }

    // Écrire les données de l'utilisateur dans le fichier
    fprintf(file, "ID: %d, Pseudo: %s, Mot de passe: %s\n", user->id, user->pseudo, user->password);
    fclose(file);
}

int user_exists(const char *pseudo) {
    // Ouvrir le fichier en mode lecture
    FILE *file = fopen(DATA_FILE_USER, "r");
    if (file == NULL) {
        perror("Erreur lors de l'ouverture du fichier");
        // Si le fichier n'existe pas, l'utilisateur n'existe pas
        return 0;
    }

    char line[BUFFER_SIZE];
    while (fgets(line, sizeof(line), file)) {
        // Vérifie si le pseudo est déjà présent
        if (strstr(line, pseudo) != NULL) {
            fclose(file);
            // L'utilisateur existe déjà
            return 1;
        }
    }

    fclose(file);
    // L'utilisateur n'existe pas
    return 0;
}

int authenticate_user(const User *user) {
    // Ouvrir le fichier en mode lecture
    FILE *file = fopen(DATA_FILE_USER, "r");
    if (file == NULL) {
        perror("Erreur lors de l'ouverture du fichier");
        return 0; // Erreur d'ouverture
    }

    char line[BUFFER_SIZE];
    while (fgets(line, sizeof(line), file)) {
        User stored_user;
        
        // Enlever les retours à la ligne et les espaces
        line[strcspn(line, "\n")] = '\0';

        sscanf(line, "ID: %d, Pseudo: %11[^,], Mot de passe: %11s", &stored_user.id, stored_user.pseudo, stored_user.password);

        if (sscanf(line, "ID: %d, Pseudo: %11[^,], Mot de passe: %11s", &stored_user.id, stored_user.pseudo, stored_user.password) == 3) {
            // Comparer le pseudo et le mot de passe
            if (strcmp(stored_user.pseudo, user->pseudo) == 0 && strcmp(stored_user.password, user->password) == 0) {
                fclose(file);
                return 1; // Utilisateur authentifié avec succès
            }
        } 
    }

    fclose(file);
    return 0; // Échec de l'authentification (pseudo ou mot de passe incorrect)
}

void handle_client_signUp(int client_socket, User *user) {
    
    // Afficher les informations de l'utilisateur
    printf("Sign Up : Utilisateur reçu : ID=%d, Pseudo='%s', Mot de passe='%s'\n", user->id, user->pseudo, user->password);

    // Vérifier si l'utilisateur existe déjà
    if (user_exists(user->pseudo)) {
        const char *response = "Cet utilisateur existe déjà.";
        // send(client_socket, response, strlen(response) + 1, 0);
        close(client_socket);
        return;
    }
    
    // Sauvegarder les données de l'utilisateur dans un fichier
    save_user_to_file(user);

    // Répondre au client
    char response[BUFFER_SIZE];
    // snprintf(response, sizeof(response), "Bienvenue %s ! Vos données ont été enregistrées.", user.pseudo);
    snprintf(response, sizeof(response), "OK");
    // send(client_socket, response, strlen(response) + 1, 0);
    
    // close(client_socket);
}

// Fonction pour envoyer un message à tous les clients
void broadcast_message(Message *message, int sender_socket) {

    // Verrouiller l'accès à la liste des clients
    pthread_mutex_lock(&clients_mutex);

    for (int i = 0; i < num_clients; i++) {
        // Ne pas envoyer le message au client qui l'a envoyé
        if (client_sockets[i].client_socket != sender_socket) {
            printf("test2 mes : %s \n", message->message);
            send(client_sockets[i].client_socket, message, sizeof(Message), 0);
        }
    }
    // Libérer l'accès à la liste des clients
    pthread_mutex_unlock(&clients_mutex);
}

void handle_message(int client_socket, Message *message) {
    //User* user = get_user_by_session(client_socket);  // Récupérer l'utilisateur courant

    printf("Source: %s, Destinataire: %s, Message: %s\n", message->source, message->destinataire, message->message);

    // Traiter le message
    save_message_to_file(message);

    // Répondre au client
    const char *response = "Message envoyé";
    // send(client_socket, response, strlen(response) + 1, 0);

    const char *msg = message->message;
    // Verrouiller l'accès à la liste des clients
    pthread_mutex_lock(&clients_mutex);

    for (int i = 0; i < num_clients; i++) {
        // Ne pas envoyer le message au client qui l'a envoyé
        printf("client info : %s \n", client_sockets[i].user.pseudo);
        printf(" destinataire : %s \n", message->destinataire);
        if (strcmp(client_sockets[i].user.pseudo, message->destinataire) == 0) {
            printf("IF : client info : %s \n", client_sockets[i].user.pseudo);
            printf(" IF : destinataire : %s \n", message->destinataire);
            printf("test2 mes : %s \n", msg);
            send(client_sockets[i].client_socket, message, sizeof(Message), 0);
        }
    }
    // Libérer l'accès à la liste des clients
    pthread_mutex_unlock(&clients_mutex);

    // close(client_socket);
}

void save_message_to_file(Message *msg) {
    FILE *file = fopen("message.txt", "a");
    if (file == NULL) {
        perror("Erreur d'ouverture du fichier des messages");
        return;
    }

    // Enregistrer le message dans le fichier (format personnalisé)
    fprintf(file, "Message de %s à %s : %s\n", msg->source, msg->destinataire, msg->message);
    fclose(file);
}

// Fonction qui gère chaque client
void *handle_client(void *arg) {
    client_info *client = (client_info *)arg;
    char buffer[BUFFER_SIZE];
    int n;
    User user;
    Message message;

    int authenticated = 0;

    do {
        int code;
        if (recv(client->client_socket, &code, sizeof(int), 0) <= 0) {
            perror("Erreur de réception du code");
            close(client->client_socket);
            pthread_exit(NULL);
        }
        // En fonction du code envoyé depuis le client appeller la fonction correspondante.
        printf("code %d \n", code);
    
        switch(code){
                case 1 :
                    // Connexion du client
                    if (recv(client->client_socket, &user, sizeof(User), 0) <= 0) {
                        perror("Erreur de réception");
                        close(client->client_socket);
                        pthread_exit(NULL);
                    }
                    printf("Login : Utilisateur reçu : ID=%d, Pseudo='%s', Mot de passe='%s'\n", user.id, user.pseudo, user.password);
                    if (authenticate_user(&user)) {
                        const char *response = "\n\n Connexion réussie. Vous êtes maintenant connecté et prêt à envoyer des messages !\n\n\n";

                        send(client->client_socket, response, strlen(response) + 1, 0);

                        authenticated = 1;
                        client->user = user;

                        // Ajouter le client à la liste des clients connectés
                        pthread_mutex_lock(&clients_mutex);

                        if (num_clients < MAX_CLIENTS) {
                            client_sockets[num_clients++] = *client;
                            printf("Client connecté: %s:%d \n", inet_ntoa(client->client_addr.sin_addr), ntohs(client->client_addr.sin_port));
                        } else {
                            printf("\n Nombre maximum de clients atteint. \n");
                            close(client->client_socket);
                            free(client);
                            pthread_mutex_unlock(&clients_mutex);
                            pthread_exit(NULL);
                        }
                        pthread_mutex_unlock(&clients_mutex);
                    } else {
                        const char *response = "\n\n Échec de la connexion. Vérifiez votre mot de passe ou votre pseudo. \n";
                        send(client->client_socket, response, strlen(response) + 1, 0);
                    }
                    break;
                case 2 : 
                    if (recv(client->client_socket, &user, sizeof(User), 0) <= 0) {
                        perror("Erreur de réception");
                        close(client->client_socket);
                        pthread_exit(NULL);
                    }
                    handle_client_signUp(client->client_socket, &user);
                    break;
                case 3 : 
                    close(client->client_socket);
                    pthread_exit(NULL);
                    break;
                default : 
                    printf("\n Code invalide\n");
                    break;
        }
    } while (!authenticated);

    // Verrouiller l'accès à la liste des clients
    pthread_mutex_lock(&clients_mutex);

    for (int i = 0; i < num_clients; i++) {
        printf("Num session: %d\n", client_sockets[i].client_socket);        
    }
    pthread_mutex_unlock(&clients_mutex); 
    
    while (1) {
        int code2;
        sleep(5);
        if (recv(client->client_socket, &code2, sizeof(int), 0) <= 0) {
            perror("Erreur de réception du code");
            close(client->client_socket);
            pthread_exit(NULL);
        }

        switch (code2)
        {
            case 3:
                // Boucle pour lire les messages du client
                while (1) {
                    if (recv(client->client_socket, &message, sizeof(Message), 0) <= 0) {
                        // Client déconnecté pendant le broadcast : sortir proprement
                        goto disconnect;
                    }
                    // Afficher le message reçu
                    printf("\n Message du client: %s \n", message.message);

                    // Permettre au client de quitter le mode broadcast (voir client.c: message "exit")
                    if (strcmp(message.message, "exit") == 0) {
                        break;
                    }

                    // Diffuser le message à tous les autres clients
                    broadcast_message(&message, client->client_socket);
                }
                break;
            case 4: 
                printf("n° session %d \n", client->client_socket);
                send(client->client_socket, &num_clients, sizeof(int), 0);
                // send(client->client_socket, client_sockets, sizeof(client_info), 0);
                printf("after send \n");

                if (recv(client->client_socket, &message, sizeof(Message), 0) <= 0) {
                    perror("Échec de la réception du message");
                    close(client->client_socket);
                    pthread_exit(NULL);
                }
                        
                handle_message(client->client_socket, &message);
                break;
            case 5:
                goto disconnect;
                break;
            default:
                break;
        }
    }

disconnect:
    // Retirer le client de la liste des clients connectés
    pthread_mutex_lock(&clients_mutex);
    for (int i = 0; i < num_clients; i++) {
        if (client_sockets[i].client_socket == client->client_socket) {
            client_sockets[i] = client_sockets[num_clients - 1];
            num_clients--;
            break;
        }
    }
    pthread_mutex_unlock(&clients_mutex);

    // Fermer le socket et libérer la mémoire
    close(client->client_socket);
    free(client);
    pthread_exit(NULL);
}

int main() {
    int server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    pthread_t thread_id;

    // Créer un socket serveur
    if ((server_socket = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
        perror("Erreur de création de socket");
        exit(EXIT_FAILURE);
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    // Lier le socket au port
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("Erreur de binding");
        exit(EXIT_FAILURE);
    }

    // Écouter les connexions entrantes
    if (listen(server_socket, MAX_CLIENTS) == -1) {
        perror("Erreur d'écoute");
        exit(EXIT_FAILURE);
    }

    printf("Serveur en écoute sur le port %d...\n", PORT);

    // Accepter les connexions clients
    while (1) {
        client_socket = accept(server_socket, (struct sockaddr *)&client_addr, &client_addr_len);
        if (client_socket == -1) {
            perror("Erreur d'acceptation");
            continue;
        }

        // Allouer de la mémoire pour le client
        client_info *client = malloc(sizeof(client_info));
        client->client_socket = client_socket;
        client->client_addr = client_addr;

        // Créer un thread pour gérer la communication avec ce client
        if (pthread_create(&thread_id, NULL, handle_client, (void *)client) != 0) {
            perror("Erreur de création de thread");
            close(client_socket);
            free(client);
        } else {
            // Détacher le thread pour libérer les ressources automatiquement
            pthread_detach(thread_id);
        }
    }

    close(server_socket);
    return 0;
}
