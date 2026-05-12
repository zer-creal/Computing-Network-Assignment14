#include <cstring>
#include <iostream>
#include <fstream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <chrono>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

#define BUF_SIZE 8192

int main(int argc, char* argv[]) {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    if (strcmp(argv[1], "tcp") == 0) {
        if (strcmp(argv[2], "server") == 0) {
            SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
            sockaddr_in addr = {AF_INET, htons(atoi(argv[3])), INADDR_ANY};
            bind(s, (sockaddr*)&addr, sizeof(addr));
            listen(s, 1);
            
            SOCKET c = accept(s, NULL, NULL);
            char buf[BUF_SIZE];
            int64_t total = 0;
            auto start = chrono::high_resolution_clock::now();
            int n;
            while ((n = recv(c, buf, BUF_SIZE, 0)) > 0) total += n;
            auto end = chrono::high_resolution_clock::now();
            
            cout << "TCP: " << total << " bytes, " << chrono::duration<double>(end-start).count() << "s, "
                 << (total*8)/(chrono::duration<double>(end-start).count()*1000000) << " Mbps" << endl;
            closesocket(c); closesocket(s);
        } else if (strcmp(argv[2], "client") == 0) {
            SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
            sockaddr_in addr = {AF_INET, htons(atoi(argv[4]))};
            inet_pton(AF_INET, argv[3], &addr.sin_addr);
            connect(s, (sockaddr*)&addr, sizeof(addr));

            ifstream in(argv[5], ios::binary);
            char buf[BUF_SIZE];
            int64_t total = 0;
            auto start = chrono::high_resolution_clock::now();
            while (in.read(buf, BUF_SIZE) || in.gcount() > 0) {
                int n = in.gcount();
                send(s, buf, n, 0);
                total += n;
            }
            auto end = chrono::high_resolution_clock::now();
            
            cout << "TCP: " << total << " bytes, " << chrono::duration<double>(end-start).count() << "s, "
                 << (total*8)/(chrono::duration<double>(end-start).count()*1000000) << " Mbps" << endl;
            closesocket(s);
        }
    } else if (strcmp(argv[1], "udp") == 0) {
        if (strcmp(argv[2], "server") == 0) {
            SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
            sockaddr_in addr = {AF_INET, htons(atoi(argv[3])), INADDR_ANY};
            bind(s, (sockaddr*)&addr, sizeof(addr));
            
            char buf[BUF_SIZE];
            int64_t total = 0;
            sockaddr_in from;
            int fromlen = sizeof(from);
            auto start = chrono::high_resolution_clock::now();
            int n;
            while ((n = recvfrom(s, buf, BUF_SIZE, 0, (sockaddr*)&from, &fromlen)) > 0) {
                total += n;
            }
            auto end = chrono::high_resolution_clock::now();
            
            cout << "UDP: " << total << " bytes, " << chrono::duration<double>(end-start).count() << "s, "
                 << (total*8)/(chrono::duration<double>(end-start).count()*1000000) << " Mbps" << endl;
            closesocket(s);
        } else if (strcmp(argv[2], "client") == 0) {
            SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
            sockaddr_in addr = {AF_INET, htons(atoi(argv[4]))};
            inet_pton(AF_INET, argv[3], &addr.sin_addr);

            ifstream in(argv[5], ios::binary);
            char buf[BUF_SIZE];
            int64_t total = 0;
            auto start = chrono::high_resolution_clock::now();
            while (in.read(buf, BUF_SIZE) || in.gcount() > 0) {
                int n = in.gcount();
                sendto(s, buf, n, 0, (sockaddr*)&addr, sizeof(addr));
                total += n;
            }
            auto end = chrono::high_resolution_clock::now();
            
            cout << "UDP: " << total << " bytes, " << chrono::duration<double>(end-start).count() << "s, "
                 << (total*8)/(chrono::duration<double>(end-start).count()*1000000) << " Mbps" << endl;
            closesocket(s);
        }
    }

    WSACleanup();
    return 0;
}