#include <cstring>
#include <iostream>
#include <fstream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <chrono>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

#define BUF_SIZE 65536
#define FILE_NAME_SIZE 256

enum Mode { TCP_SERVER, TCP_CLIENT, UDP_SENDER, UDP_RECEIVER };

void printUsage(const char* progName) {
    cout << "Usage: " << progName << " <mode> [args]" << endl;
    cout << endl;
    cout << "TCP Mode:" << endl;
    cout << "  " << progName << " tcp server <port>           - Start TCP server" << endl;
    cout << "  " << progName << " tcp client <ip> <port>     - Start TCP client" << endl;
    cout << endl;
    cout << "UDP Mode:" << endl;
    cout << "  " << progName << " udp sender <ip> <port>      - Start UDP sender" << endl;
    cout << "  " << progName << " udp receiver <port>         - Start UDP receiver" << endl;
}

bool initNetwork() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Network initialization failed." << endl;
        return false;
    }
    return true;
}

void cleanupNetwork() {
    WSACleanup();
}

int64_t getFileSize(const char* filename) {
    ifstream file(filename, ios::binary | ios::ate);
    if (!file) return -1;
    return file.tellg();
}

double calculateSpeed(int64_t bytes, double elapsedSec) {
    if (elapsedSec <= 0) return 0;
    return (bytes * 8.0) / (elapsedSec * 1000000.0);
}

int tcpServer(int port, const char* saveFile) {
    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket == INVALID_SOCKET) {
        cout << "Socket creation failed." << endl;
        return -1;
    }

    sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        cout << "Bind failed. Error: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        return -1;
    }

    if (listen(serverSocket, 1) == SOCKET_ERROR) {
        cout << "Listen failed." << endl;
        closesocket(serverSocket);
        return -1;
    }

    cout << "TCP Server listening on port " << port << "..." << endl;

    SOCKET clientSocket = accept(serverSocket, NULL, NULL);
    if (clientSocket == INVALID_SOCKET) {
        cout << "Accept failed." << endl;
        closesocket(serverSocket);
        return -1;
    }

    cout << "Client connected. Receiving file..." << endl;

    char fileName[FILE_NAME_SIZE];
    int64_t fileSize;
    recv(clientSocket, fileName, FILE_NAME_SIZE, 0);
    recv(clientSocket, (char*)&fileSize, sizeof(int64_t), 0);

    cout << "Receiving file: " << fileName << " (" << fileSize << " bytes)" << endl;

    ofstream outFile(saveFile, ios::binary);
    if (!outFile) {
        cout << "Cannot create output file." << endl;
        closesocket(clientSocket);
        closesocket(serverSocket);
        return -1;
    }

    char buf[BUF_SIZE];
    int64_t totalReceived = 0;
    int recvlen;

    auto startTime = chrono::high_resolution_clock::now();

    while (totalReceived < fileSize) {
        recvlen = recv(clientSocket, buf, BUF_SIZE, 0);
        if (recvlen <= 0) break;
        outFile.write(buf, recvlen);
        totalReceived += recvlen;
    }

    auto endTime = chrono::high_resolution_clock::now();
    double elapsed = chrono::duration<double>(endTime - startTime).count();

    outFile.close();
    closesocket(clientSocket);
    closesocket(serverSocket);

    cout << "File received: " << totalReceived << " bytes in " << elapsed << " seconds" << endl;
    cout << "Speed: " << calculateSpeed(totalReceived, elapsed) << " Mbps" << endl;

    return 0;
}

int tcpClient(const char* ip, int port, const char* filename) {
    SOCKET clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket == INVALID_SOCKET) {
        cout << "Socket creation failed." << endl;
        return -1;
    }

    sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, ip, &serverAddr.sin_addr);

    if (connect(clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        cout << "Connect failed. Error: " << WSAGetLastError() << endl;
        closesocket(clientSocket);
        return -1;
    }

    cout << "Connected to server. Sending file..." << endl;

    int64_t fileSize = getFileSize(filename);
    if (fileSize < 0) {
        cout << "Cannot open file: " << filename << endl;
        closesocket(clientSocket);
        return -1;
    }

    const char* fileNameOnly = filename + strlen(filename) - 1;
    while (fileNameOnly > filename && *(fileNameOnly - 1) != '\\' && *(fileNameOnly - 1) != '/') {
        fileNameOnly--;
    }

    send(clientSocket, fileNameOnly, FILE_NAME_SIZE, 0);
    send(clientSocket, (char*)&fileSize, sizeof(int64_t), 0);

    cout << "Sending file: " << filename << " (" << fileSize << " bytes)" << endl;

    ifstream inFile(filename, ios::binary);
    if (!inFile) {
        cout << "Cannot open file." << endl;
        closesocket(clientSocket);
        return -1;
    }

    char buf[BUF_SIZE];
    int64_t totalSent = 0;
    int readLen;

    auto startTime = chrono::high_resolution_clock::now();

    while ((readLen = inFile.read(buf, BUF_SIZE).gcount()) > 0) {
        int sent = send(clientSocket, buf, readLen, 0);
        if (sent == SOCKET_ERROR) break;
        totalSent += sent;
    }

    auto endTime = chrono::high_resolution_clock::now();
    double elapsed = chrono::duration<double>(endTime - startTime).count();

    inFile.close();
    closesocket(clientSocket);

    cout << "File sent: " << totalSent << " bytes in " << elapsed << " seconds" << endl;
    cout << "Speed: " << calculateSpeed(totalSent, elapsed) << " Mbps" << endl;

    return 0;
}

int udpSender(const char* ip, int port, const char* filename) {
    SOCKET senderSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (senderSocket == INVALID_SOCKET) {
        cout << "Socket creation failed." << endl;
        return -1;
    }

    int bufSize = 1024 * 1024;
    setsockopt(senderSocket, SOL_SOCKET, SO_SNDBUF, (char*)&bufSize, sizeof(bufSize));

    sockaddr_in destAddr;
    memset(&destAddr, 0, sizeof(destAddr));
    destAddr.sin_family = AF_INET;
    destAddr.sin_port = htons(port);
    inet_pton(AF_INET, ip, &destAddr.sin_addr);

    int64_t fileSize = getFileSize(filename);
    if (fileSize < 0) {
        cout << "Cannot open file: " << filename << endl;
        closesocket(senderSocket);
        return -1;
    }

    ifstream inFile(filename, ios::binary);
    if (!inFile) {
        cout << "Cannot open file." << endl;
        closesocket(senderSocket);
        return -1;
    }

    const char* fileNameOnly = filename + strlen(filename) - 1;
    while (fileNameOnly > filename && *(fileNameOnly - 1) != '\\' && *(fileNameOnly - 1) != '/') {
        fileNameOnly--;
    }

    char headerBuf[FILE_NAME_SIZE + sizeof(int64_t)];
    strcpy(headerBuf, fileNameOnly);
    *(int64_t*)(headerBuf + FILE_NAME_SIZE) = fileSize;
    sendto(senderSocket, headerBuf, FILE_NAME_SIZE + sizeof(int64_t), 0, (sockaddr*)&destAddr, sizeof(destAddr));

    cout << "Sending file: " << filename << " (" << fileSize << " bytes) via UDP" << endl;

    char buf[BUF_SIZE];
    int64_t totalSent = 0;
    int seqNum = 0;

    auto startTime = chrono::high_resolution_clock::now();

    while (inFile.read(buf + 4, BUF_SIZE - 4)) {
        *(int*)buf = seqNum++;
        int readLen = inFile.gcount();
        sendto(senderSocket, buf, readLen + 4, 0, (sockaddr*)&destAddr, sizeof(destAddr));
        totalSent += readLen;
    }

    int lastLen = inFile.gcount();
    if (lastLen > 0) {
        *(int*)buf = seqNum;
        sendto(senderSocket, buf, lastLen + 4, 0, (sockaddr*)&destAddr, sizeof(destAddr));
        totalSent += lastLen;
    }

    auto endTime = chrono::high_resolution_clock::now();
    double elapsed = chrono::duration<double>(endTime - startTime).count();

    int endMarker = -1;
    sendto(senderSocket, (char*)&endMarker, sizeof(int), 0, (sockaddr*)&destAddr, sizeof(destAddr));

    inFile.close();
    closesocket(senderSocket);

    cout << "File sent: " << totalSent << " bytes in " << elapsed << " seconds" << endl;
    cout << "Speed: " << calculateSpeed(totalSent, elapsed) << " Mbps" << endl;

    return 0;
}

int udpReceiver(int port, const char* saveFile) {
    SOCKET receiverSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (receiverSocket == INVALID_SOCKET) {
        cout << "Socket creation failed." << endl;
        return -1;
    }

    int bufSize = 1024 * 1024;
    setsockopt(receiverSocket, SOL_SOCKET, SO_RCVBUF, (char*)&bufSize, sizeof(bufSize));

    sockaddr_in localAddr;
    memset(&localAddr, 0, sizeof(localAddr));
    localAddr.sin_family = AF_INET;
    localAddr.sin_port = htons(port);
    localAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(receiverSocket, (sockaddr*)&localAddr, sizeof(localAddr)) == SOCKET_ERROR) {
        cout << "Bind failed. Error: " << WSAGetLastError() << endl;
        closesocket(receiverSocket);
        return -1;
    }

    cout << "UDP Receiver listening on port " << port << "..." << endl;

    char headerBuf[FILE_NAME_SIZE + sizeof(int64_t)];
    sockaddr_in senderAddr;
    int senderLen = sizeof(senderAddr);

    recvfrom(receiverSocket, headerBuf, FILE_NAME_SIZE + sizeof(int64_t), 0, (sockaddr*)&senderAddr, &senderLen);

    char fileName[FILE_NAME_SIZE];
    int64_t fileSize;
    strcpy(fileName, headerBuf);
    fileSize = *(int64_t*)(headerBuf + FILE_NAME_SIZE);

    cout << "Receiving file: " << fileName << " (" << fileSize << " bytes)" << endl;

    ofstream outFile(saveFile, ios::binary);
    if (!outFile) {
        cout << "Cannot create output file." << endl;
        closesocket(receiverSocket);
        return -1;
    }

    char buf[BUF_SIZE];
    int64_t totalReceived = 0;
    int expectedSeq = 0;

    auto startTime = chrono::high_resolution_clock::now();

    while (true) {
        int recvlen = recvfrom(receiverSocket, buf, BUF_SIZE, 0, (sockaddr*)&senderAddr, &senderLen);
        if (recvlen <= 0) break;

        int seqNum = *(int*)buf;
        if (seqNum == -1) break;

        if (seqNum == expectedSeq) {
            outFile.write(buf + 4, recvlen - 4);
            totalReceived += recvlen - 4;
            expectedSeq++;
        }
    }

    auto endTime = chrono::high_resolution_clock::now();
    double elapsed = chrono::duration<double>(endTime - startTime).count();

    outFile.close();
    closesocket(receiverSocket);

    cout << "File received: " << totalReceived << " bytes in " << elapsed << " seconds" << endl;
    cout << "Speed: " << calculateSpeed(totalReceived, elapsed) << " Mbps" << endl;

    return 0;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printUsage(argv[0]);
        return -1;
    }

    if (!initNetwork()) {
        return -1;
    }

    int result = -1;

    if (strcmp(argv[1], "tcp") == 0) {
        if (strcmp(argv[2], "server") == 0 && argc >= 5) {
            int port = atoi(argv[3]);
            result = tcpServer(port, argv[4]);
        } else if (strcmp(argv[2], "client") == 0 && argc >= 5) {
            int port = atoi(argv[4]);
            result = tcpClient(argv[3], port, argv[5]);
        } else {
            printUsage(argv[0]);
        }
    } else if (strcmp(argv[1], "udp") == 0) {
        if (strcmp(argv[2], "sender") == 0 && argc >= 5) {
            int port = atoi(argv[4]);
            result = udpSender(argv[3], port, argv[5]);
        } else if (strcmp(argv[2], "receiver") == 0 && argc >= 4) {
            int port = atoi(argv[3]);
            result = udpReceiver(port, argv[4]);
        } else {
            printUsage(argv[0]);
        }
    } else {
        printUsage(argv[0]);
    }

    cleanupNetwork();
    return result;
}