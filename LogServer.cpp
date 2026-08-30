#include <iostream>
#include <net/if.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/un.h>
#include <errno.h>
#include <arpa/inet.h>
#include <fstream>
#include <unistd.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <pthread.h>

using namespace std;
const char *logFilePath  = "./logFile";
struct sockaddr_in serverAddress;
struct sockaddr_in clientAddress;
socklen_t clientAddressLength  = sizeof(clientAddress);
pthread_mutex_t logMutex;
pthread_t logHandlerThread;
bool is_running = true;
int socketDescriptor;
const int BUF_LEN = 4096;
char buf[BUF_LEN];
const int SERVER_PORT  = 8080;

void handleShutdownSignal(int signal){
    if (signal == SIGINT){

        is_running = false;

    }
}

void registerSignalHandler() {

    struct sigaction shutdownAction;

    shutdownAction.sa_handler = handleShutdownSignal;

    sigemptyset(&shutdownAction.sa_mask);

    shutdownAction.sa_flags = 0;

    sigaction(SIGINT, &shutdownAction, nullptr);
}

void cleanupResources() {
    if (pthread_join(logHandlerThread, nullptr) != 0) {
        std::cerr << "ERROR join log handler thread." 
        << std::endl;
    }

    if (pthread_mutex_destroy(&logMutex) != 0) {
        std::cerr << "ERROR to destroy mutex." 
        << std::endl;
    }

    if (close(socketDescriptor) != 0) {
        std::cerr << "ERROR to close socket descriptor: " 
        << strerror(errno) << std::endl;
    }
}


void dumpLogFile(){
 
    int logFileDescriptor = open(logFilePath, O_RDONLY);
    if (logFileDescriptor < 0) {
        std::cerr << "ERROR to open log file: " 
        << strerror(errno) 
        << std::endl;
        return; 
    }

    // Buffer to store read content
    const int BUFFER_SIZE = 4096;

    char buffer[BUFFER_SIZE];

    ssize_t bytesRead;

    // Read  display file 
    while ((bytesRead = read(logFileDescriptor, buffer, BUFFER_SIZE)) > 0) {
        std::cout.write(buffer, bytesRead);
    }

    if (bytesRead < 0) {
        std::cerr << "ERROR to read log file: " 
        << strerror(errno) << std::endl;
    }

    close(logFileDescriptor);
}



void setLogLevel(){
    int input;
    string level;
    std::cout << "\n\n=============================" << std::endl;
    std::cout << "Select the log severity level";
    std::cout << "\n============================="<< std::endl;
    std::cout << "[1] DEBUG\n";
    std::cout << "[2] WARNING\n";
    std::cout << "[3] ERROR\n";
    std::cout << "[4] CRITICAL\n";
    std::cout << "--------------------" << std::endl;
    std::cout << "Enter your choice: ";
    cin >> input;
    if (input == 1) {
        level = "DEBUG";
    } else if (input == 2) {
        level = "WARNING";
    } else if (input == 3) {
        level = "ERROR";
    } else if (input == 4) {
        level = "CRITICAL";
    } else {
        std::cout << "Invalid option. Please try again." << std::endl;
    }
    memset(buf,0,BUF_LEN);
    int len = sprintf(buf, "Set Log Level=%s", level.c_str()) + 1;
    sendto(socketDescriptor, buf, len, 0, (struct sockaddr *)&clientAddress, clientAddressLength);
    std::cout << "Log level sent to client: " << buf << std::endl;
}


void* logCollectorThread(void* socketArgument) {
    int socketDescriptor = *(int*)socketArgument;
    struct timeval timeout = {1, 0}; 
    if (setsockopt(socketDescriptor, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
        perror(" to set socket timeout");
        pthread_exit(nullptr);
    }
    // Open the log file 
    int logFileDescriptor = open(logFilePath, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (logFileDescriptor < 0) {
        std::cerr << "Error to open log file at " << logFilePath << ": " << strerror(errno) << std::endl;
        pthread_exit(nullptr); 
    }

    while (is_running) {
        char messageBuffer[BUF_LEN] = {0}; 

        pthread_mutex_lock(&logMutex);

        // Receive 
        int rcvMsgLen = recvfrom(socketDescriptor, messageBuffer, BUF_LEN, 0,
                                 (struct sockaddr*)&clientAddress, &clientAddressLength);
        if (rcvMsgLen > 0) {
            // Write 
            if (write(logFileDescriptor, messageBuffer, rcvMsgLen) < 0) {
                std::cerr << "Error to write to log file " << strerror(errno) << std::endl;
            }
        } else {
            sleep(1); 
        }
        pthread_mutex_unlock(&logMutex);
    }
    close(logFileDescriptor);
    return nullptr;
}

int main(void) {
    // signal
    registerSignalHandler();

    if (pthread_mutex_init(&logMutex, nullptr) != 0) {
        std::cerr << "Error Mutex initialization ." 
        << std::endl;
        return EXIT_FAILURE;
    }

    // socket creation
    socketDescriptor = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socketDescriptor == -1) {
        std::cerr << "Socket creation error: " 
        << strerror(errno) 
        << std::endl;
        return EXIT_FAILURE;
    }
    // Set the socket to non-blocking mode
    if (fcntl(socketDescriptor, F_SETFL, O_NONBLOCK) == -1) {
        std::cerr << "Failed to set socket to non-blocking mode: " 
                << strerror(errno) 
                << std::endl;
        return EXIT_FAILURE;
    }
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    serverAddress.sin_port = htons(SERVER_PORT);

    serverAddress.sin_family = AF_INET;

    // Bind 
    bool bindSuccess = (bind(socketDescriptor, 
    (struct sockaddr *)&serverAddress, sizeof(serverAddress)) >= 0);
    if (!bindSuccess) {
        std::cerr << "Binding socket error : " 
        << strerror(errno) << std::endl;
        return EXIT_FAILURE;
    }
    pthread_create(&logHandlerThread, nullptr, logCollectorThread, &socketDescriptor);
    while (is_running) {
        std::cout << "\n==================" << std::endl;
        std::cout << "Menu Options";
        std::cout << "\n==================" << std::endl;
        std::cout << "1. Set the log level" << std::endl;
        std::cout << "2. Dump the log file" << std::endl;
        std::cout << "0. Shut down" << std::endl;
        std::cout << "--------------------" << std::endl;
        std::cout << "Enter your choice: ";

        int userChoice;
        if (!(std::cin >> userChoice)) { 
            std::cin.clear();            
            std::cin.ignore(BUF_LEN, '\n'); 
            std::cerr << "Invalid input. Please enter a number.\n";
            continue;
        }

        // Handle menu options
        if (userChoice == 1) {
            setLogLevel();
        } else if (userChoice == 2) {
            dumpLogFile();
        } else if (userChoice == 0) {
            std::cout << "Shutting down...\n";
            is_running = false;
        } else {
            std::cerr << "Invalid option. Please select a valid choice.\n";
        }
    }
    cleanupResources();
    return 0;
}
