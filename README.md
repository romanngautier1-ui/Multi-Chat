# Multi-chat TCP (C + pthread)

Petit projet de chat multi-clients en **C** basé sur des **sockets TCP** et des **threads** (`pthread`).

- Le serveur accepte plusieurs clients (jusqu’à `MAX_CLIENTS`).
- Après authentification, un client peut :
  - envoyer des messages **en broadcast** (à tous les autres clients connectés)
  - envoyer des messages **privés** (à un pseudo précis)
- Les utilisateurs et messages sont persistés dans des fichiers texte.

> Ce projet est pensé pour un contexte pédagogique (réseau/threads). Il n’est pas sécurisé (mots de passe en clair, pas de chiffrement, protocole binaire “maison”).

## Fonctionnalités

- Inscription (Sign Up) et connexion (Login)
- Gestion multi-clients via **un thread par client** côté serveur
- Réception asynchrone côté client via un thread de réception
- Broadcast (diffusion) et message privé (routage par pseudo)
- Persistance :
  - `user.txt` : base utilisateurs
  - `message.txt` : historique des messages

## Prérequis

- macOS / Linux (POSIX)
- Un compilateur C : `cc` / `clang` / `gcc`
- `pthread`

## Démarrage rapide

### 1) Compiler

Depuis la racine du projet :

```bash
cc -Wall -Wextra -O2 -pthread server.c -o ser
cc -Wall -Wextra -O2 -pthread client.c -o cli
```

### 2) Lancer le serveur

```bash
./ser
```

Le serveur écoute par défaut sur le port **8080** (voir `#define PORT 8080` dans `server.c`).

### 3) Lancer un ou plusieurs clients

Dans un autre terminal (et autant de fois que nécessaire) :

```bash
./cli [IP_SERVEUR] [PORT]
```

Exemples :

```bash
./cli
./cli 192.168.1.10 8080
```

## Utilisation (côté client)

### Menu 1 — Authentification

Au démarrage, le client propose :

- `1` : Login
- `2` : Sign up
- `3` : Exit

Contraintes importantes :

- `pseudo` : **11 caractères max** (buffer `char pseudo[12]`)
- `password` : **11 caractères max**

### Menu 2 — Chat (après Login)

Après une connexion réussie :

- `1` : envoyer un message **broadcast**
- `2` : envoyer un message **privé**
- `3` : déconnexion

#### Broadcast

Saisir un message puis valider. Le serveur le renvoie à tous les clients connectés **sauf l’émetteur**.

#### Message privé

- saisir le pseudo du destinataire
- saisir le message

Le serveur route le message vers le client connecté dont le pseudo correspond au destinataire.

## Architecture & protocole (résumé)

Le protocole est volontairement simple : le client envoie d’abord un **code `int`**, puis éventuellement une structure (`User` / `Message`) envoyée “brute” via `send()`.

### Structures échangées

Côté client et serveur, on utilise :

```c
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
```

> Important : comme les structures sont envoyées directement sur le réseau, **client et serveur doivent être compilés de façon compatible** (même architecture, même padding/ABI).

### Codes (phase 1 : avant login)

Envoyés au serveur dans `handle_client()` :

- `1` : login → le client envoie ensuite un `User`
- `2` : signup → le client envoie ensuite un `User`
- `3` : exit → fermeture côté serveur

### Codes (phase 2 : après login)

Envoyés au serveur dans la boucle principale :

- `3` : mode broadcast → le client envoie ensuite des `Message` successifs
- `4` : message privé → le serveur renvoie d’abord `num_clients` (int), puis le client envoie un `Message`
- `5` : déconnexion

## Fichiers de données

- `user.txt`
  - Format (exemple) : `ID: 1, Pseudo: alice, Mot de passe: secret`
  - Utilisé par le serveur pour `sign up` et `login`
  - Fichier généré localement (non versionné)

- `message.txt`
  - Format (exemple) : `Message de alice à bob : salut`
  - Alimenté par le serveur lors de la réception d’un message privé
  - Fichier généré localement (non versionné)

## Contenu du dépôt

- `server.c`, `client.c` : sources principales (port 8080 par défaut)
- `.gitignore` : ignore les binaires et les fichiers de données générés (`user.txt`, `message.txt`)

## Limitations connues

- **Sécurité** : mots de passe en clair, pas de chiffrement TLS, pas d’authentification robuste.
- **Protocole binaire non portable** : envoi de `struct` directement.
- **Gestion broadcast** : le serveur entre dans une boucle de réception dédiée après `code=3`. Selon la séquence d’utilisation côté client, cela peut empêcher un retour propre au menu. (À traiter si vous souhaitez une UX plus robuste.)
- `MAX_CLIENTS` limité à 10 (`server.c`).

## Dépannage

- `Erreur de binding` / port déjà utilisé :
  - vérifier qui écoute sur 8080 :

    ```bash
    lsof -nP -iTCP:8080 -sTCP:LISTEN
    ```

  - arrêter le processus puis relancer `./ser`

- `Erreur de connexion au serveur` côté client :
  - vérifier que le serveur tourne
  - vérifier l’IP/port passés à l’exécution (ou les valeurs par défaut dans le client)

## Réinitialiser les données

Pour repartir de zéro (utilisateurs + historique), vous pouvez supprimer les fichiers :

```bash
rm -f user.txt message.txt
```

## Idées d’amélioration (piste)

- Sérialisation (JSON / protobuf / format texte) au lieu d’envoyer des `struct`
- Hashage des mots de passe
- Liste des utilisateurs connectés réellement transmise au client
- Broadcast + privé dans un protocole d’état plus clair (éviter les boucles infinies par “mode”)
