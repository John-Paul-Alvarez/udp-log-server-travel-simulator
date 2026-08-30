#include <iostream>
#include "Logger.h"
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <sys/un.h>
#include <pthread.h>
#include <ctime>

using namespace std;
struct sockaddr_in serverAddress;
socklen_t addrlen;
pthread_t logRecvThread;
pthread_mutex_t logMutex;
int socketDescriptor;
LOG_LEVEL currentLogLevel;
const int BUF_LEN = 4192;
char buf[BUF_LEN];
const int SERVER_PORT = 8080;
const char SERVE_IP[] = "127.0.0.1"; 
bool is_running = true;

void SetLogLevel(LOG_LEVEL level) {
currentLogLevel = level;
}
void Log(LOG_LEVEL level, const char *prog, const char *func, int line, const char *message){
    if (level >= currentLogLevel) {
        time_t now = time(0);

        char *dt = ctime(&now);

        memset(buf,0,BUF_LEN);

        char levelStr[][16]={"DEBUG", "WARNING", "ERROR", "CRITICAL"};
        int len = sprintf(buf, "%s %s %s:%s:%d %s\n", dt, levelStr[level], prog, func, line, message);

        sendto(socketDescriptor, buf, len, 0, (struct sockaddr *)&serverAddress, sizeof(serverAddress));
    }
}
void ExitLog(){
    is_running = false;
    // Wait for the thread to finish
    if (pthread_join(logRecvThread, nullptr) != 0) {
        perror("ERROR join log receiver thread");
    }

    // Destroy the mutex
    if (pthread_mutex_destroy(&logMutex) != 0) {
        perror("ERROR destroy mutex");
    }
    close(socketDescriptor);
}

// Thread function to receive logs, parse log levels, and update the current log level.
void* logReceiverThread(void *arg) {
    struct timeval timeout = {1, 0}; 
    int socketFd = *(int*)arg;
    if (setsockopt(socketFd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout)) < 0) {
        perror("ERROR to set socket timeout");
        pthread_exit(nullptr);
    }
    while (is_running) {
        memset(buf, 0, BUF_LEN); 

        pthread_mutex_lock(&logMutex); 

        int size = recvfrom(socketFd, buf, BUF_LEN, 0, (struct sockaddr *)&serverAddress, &addrlen);

        if (size > 0) {
            std::string msg(buf); // Convert buffer to a string
            size_t delimiterPos = msg.find("="); // Find the '=' character

            if (delimiterPos != std::string::npos) {
                std::string logLevel = msg.substr(delimiterPos + 1); // Extract log level

                if (logLevel == "DEBUG") currentLogLevel = DEBUG;
                else if (logLevel == "WARNING") currentLogLevel = WARNING;
                else if (logLevel == "ERROR") currentLogLevel = ERROR;
                else if (logLevel == "CRITICAL") currentLogLevel = CRITICAL;
            }
        } else {
            sleep(1); 
        }
        pthread_mutex_unlock(&logMutex); 
    }
    return nullptr;
}

int InitializeLog() {
    addrlen = sizeof(serverAddress);
    pthread_mutex_init(&logMutex, nullptr);
    if ((socketDescriptor = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) == -1) {

        std::cerr << "error to create socket" << std::endl;

        exit(EXIT_FAILURE);
    }

    memset(&serverAddress, 0, sizeof(serverAddress));

    serverAddress.sin_addr.s_addr = inet_addr(SERVE_IP);

    serverAddress.sin_port = htons(SERVER_PORT);


    serverAddress.sin_family = AF_INET;
    
    is_running = true;
    // Start the log receiver thread
    pthread_create(&logRecvThread, nullptr, 
    logReceiverThread, &socketDescriptor);
    return 0;
}


