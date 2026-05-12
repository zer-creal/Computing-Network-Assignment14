# Computing Network Assignment

计算机网络作业 - Socket 文件传输程序

## 功能

实现 TCP 和 UDP 协议的大文件传输，并比较传输速率。

## 编译

```bash
g++ main.cpp -o ft.exe -lws2_32
```

## 使用方法

### TCP 传输

```bash
# 服务端
./ft.exe tcp server 端口号

# 客户端
./ft.exe tcp client 服务器IP 端口号 文件名
```

### UDP 传输

```bash
# 服务端
./ft.exe udp server 端口号

# 客户端
./ft.exe udp client 服务器IP 端口号 文件名
```

## 示例

```bash
# 终端1: 启动 TCP 服务端
./ft.exe tcp server 8888

# 终端2: 启动 TCP 客户端
./ft.exe tcp client 127.0.0.1 8888 test_large.txt
```

## 文件说明

- `Task2/main.cpp` - 主要源代码
- `Task2/test_large.txt` - 测试用的大文件