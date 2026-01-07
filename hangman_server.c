#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

#ifdef _WIN32
    #include <winsock2.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <unistd.h>
#endif

#define PORT 8080
#define BUFFER_SIZE 4096

char wordBank[10][20] = {
    "PROGRAMMING", "COMPUTER", "PROFESSOR", "COLLEGE", "KEYBOARD",
    "VARIABLE", "STUDENT", "PROJECT", "LANGUAGE", "COMPILE"
};

// Game state
typedef struct {
    char targetWord[20];
    char displayWord[20];
    char usedLetters[26];
    int mistakes;
    int maxMistakes;
    int wordLength;
    int usedCount;
    int gameOver;
    int won;
} GameState;

GameState currentGame;

void initGame() {
    srand(time(0));
    int randomIndex = rand() % 10;
    strcpy(currentGame.targetWord, wordBank[randomIndex]);
    currentGame.wordLength = strlen(currentGame.targetWord);
    
    for (int i = 0; i < currentGame.wordLength; i++) {
        currentGame.displayWord[i] = '_';
    }
    currentGame.displayWord[currentGame.wordLength] = '\0';
    
    currentGame.mistakes = 0;
    currentGame.maxMistakes = 6;
    currentGame.usedCount = 0;
    currentGame.gameOver = 0;
    currentGame.won = 0;
    memset(currentGame.usedLetters, 0, 26);
}

void handleGuess(char guess) {
    guess = toupper(guess);
    
    // Check if already guessed
    int alreadyGuessed = 0;
    for(int i = 0; i < currentGame.usedCount; i++) {
        if(currentGame.usedLetters[i] == guess) {
            alreadyGuessed = 1;
            return;
        }
    }
    
    currentGame.usedLetters[currentGame.usedCount++] = guess;
    
    int found = 0;
    for (int i = 0; i < currentGame.wordLength; i++) {
        if (currentGame.targetWord[i] == guess) {
            currentGame.displayWord[i] = guess;
            found = 1;
        }
    }
    
    if (!found) {
        currentGame.mistakes++;
    }
    
    // Check win/loss
    if (strcmp(currentGame.targetWord, currentGame.displayWord) == 0) {
        currentGame.gameOver = 1;
        currentGame.won = 1;
    } else if (currentGame.mistakes >= currentGame.maxMistakes) {
        currentGame.gameOver = 1;
        currentGame.won = 0;
    }
}

void sendResponse(int client_sock, const char* response) {
    char header[BUFFER_SIZE];
    snprintf(header, BUFFER_SIZE,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Content-Length: %lu\r\n"
        "\r\n"
        "%s", strlen(response), response);
    
    send(client_sock, header, strlen(header), 0);
}

void handleRequest(int client_sock, char* request) {
    char response[BUFFER_SIZE];
    
    // Make a copy since strtok modifies the string
    char request_copy[BUFFER_SIZE];
    strncpy(request_copy, request, BUFFER_SIZE - 1);
    request_copy[BUFFER_SIZE - 1] = '\0';
    
    // Handle OPTIONS (CORS preflight)
    if (strncmp(request_copy, "OPTIONS", 7) == 0) {
        char* options_response = "HTTP/1.1 204 No Content\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type\r\n\r\n";
        send(client_sock, options_response, strlen(options_response), 0);
        return;
    }
    
    // GET /new - Start new game
    if (strstr(request_copy, "GET /new")) {
        initGame();
        snprintf(response, BUFFER_SIZE,
            "{\"status\":\"new_game\",\"wordLength\":%d,\"displayWord\":\"%s\",\"mistakes\":%d,\"maxMistakes\":%d}",
            currentGame.wordLength, currentGame.displayWord, currentGame.mistakes, currentGame.maxMistakes);
        sendResponse(client_sock, response);
    }
    // GET /state - Get current game state
    else if (strstr(request_copy, "GET /state")) {
        // Build used letters string
        char usedStr[80] = "";
        for(int i = 0; i < currentGame.usedCount; i++) {
            char temp[3];
            snprintf(temp, 3, "%c,", currentGame.usedLetters[i]);
            strcat(usedStr, temp);
        }
        if (strlen(usedStr) > 0) usedStr[strlen(usedStr)-1] = '\0'; // Remove last comma
        
        snprintf(response, BUFFER_SIZE,
            "{\"displayWord\":\"%s\",\"mistakes\":%d,\"maxMistakes\":%d,\"gameOver\":%d,\"won\":%d,\"targetWord\":\"%s\",\"usedLetters\":\"%s\"}",
            currentGame.displayWord, currentGame.mistakes, currentGame.maxMistakes, 
            currentGame.gameOver, currentGame.won, 
            currentGame.gameOver ? currentGame.targetWord : "", usedStr);
        sendResponse(client_sock, response);
    }
    // POST /guess - Make a guess
    else if (strstr(request_copy, "POST /guess")) {
        char* body = strstr(request_copy, "\r\n\r\n");
        if (body) {
            body += 4; // Skip the \r\n\r\n
            // Find the actual letter in the body
            while (*body && !isalpha(*body)) body++;
            if (*body && isalpha(*body) && !currentGame.gameOver) {
                handleGuess(*body);
            }
            
            char usedStr[80] = "";
            for(int i = 0; i < currentGame.usedCount; i++) {
                char temp[3];
                snprintf(temp, 3, "%c,", currentGame.usedLetters[i]);
                strcat(usedStr, temp);
            }
            if (strlen(usedStr) > 0) usedStr[strlen(usedStr)-1] = '\0';
            
            snprintf(response, BUFFER_SIZE,
                "{\"displayWord\":\"%s\",\"mistakes\":%d,\"maxMistakes\":%d,\"gameOver\":%d,\"won\":%d,\"targetWord\":\"%s\",\"usedLetters\":\"%s\"}",
                currentGame.displayWord, currentGame.mistakes, currentGame.maxMistakes, 
                currentGame.gameOver, currentGame.won, 
                currentGame.gameOver ? currentGame.targetWord : "", usedStr);
            sendResponse(client_sock, response);
        }
    }
    else {
        snprintf(response, BUFFER_SIZE, "{\"error\":\"Unknown endpoint\"}");
        sendResponse(client_sock, response);
    }
}

int main() {
    #ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2,2), &wsa);
    #endif
    
    int server_sock, client_sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buffer[BUFFER_SIZE];
    
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        printf("Socket creation failed\n");
        return 1;
    }
    
    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
    
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    if (bind(server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        printf("Bind failed\n");
        return 1;
    }
    
    listen(server_sock, 5);
    printf("===========================================\n");
    printf("  C HANGMAN SERVER RUNNING ON PORT %d\n", PORT);
    printf("===========================================\n");
    printf("Waiting for connections...\n\n");
    
    while(1) {
        client_sock = accept(server_sock, (struct sockaddr*)&client_addr, &client_len);
        if (client_sock < 0) continue;
        
        memset(buffer, 0, BUFFER_SIZE);
        int bytes_received = recv(client_sock, buffer, BUFFER_SIZE - 1, 0);
        
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';
            
            // Print first line of request for debugging
            char debug_line[256];
            strncpy(debug_line, buffer, 255);
            debug_line[255] = '\0';
            char* newline = strchr(debug_line, '\r');
            if (newline) *newline = '\0';
            printf("Request: %s\n", debug_line);
            
            handleRequest(client_sock, buffer);
        }
        
        #ifdef _WIN32
            closesocket(client_sock);
        #else
            close(client_sock);
        #endif
    }
    
    #ifdef _WIN32
        closesocket(server_sock);
        WSACleanup();
    #else
        close(server_sock);
    #endif
    
    return 0;
}