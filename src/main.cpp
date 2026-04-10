#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include "parser.h"
#include <unordered_map>
#include <sstream>
#include <vector>
#include <string>
#include "lru.h"
#include <fstream>
#include <sstream>  

int main(){
    //socket created
    int server_fd = socket(AF_INET , SOCK_STREAM , 0);
    
    if(server_fd == -1){
        std::cout<<"socket failet\n";
        return 1;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    std::cout<<"socket created: " << server_fd<<"\n";
    
    //bind
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(6379);
    addr.sin_addr.s_addr = INADDR_ANY;

    if(bind(server_fd , (sockaddr*)&addr , sizeof(addr)) == -1){
        std::cout<<"Bind failed\n";
        return 1;
    } 

    std::cout<<"bound to port 6379\n";

    //listen
    if(listen(server_fd , 5) == -1){
        std::cout<<"Listen failed\n";
        return 1;
    }
    
    std::cout<<"listening to port 6379\n";

    std::cout<<"waiting for client\n";
    
    std::ofstream wal("wal.log", std::ios::app);

    std::ifstream log("wal.log");
    std::string entry;
    LRUStore store(1000);

    while(std::getline(log , entry)){
        std::stringstream ss(entry);
        std::string cmd;
        ss >> cmd;

        if(cmd == "SET"){
            std::string key , value;
            ss >> key >> value;

            store.set(key , value);
        }

        else if(cmd == "DEL"){
            std::string key;
            ss >> key;

            store.del(key);
        }

        else if(cmd == "EXPIRE"){
            std::string key;
            int seconds;

            ss >> key >> seconds;

            store.expire(key , seconds);
        }
    }
    log.close();
    std::cout<<"WAL replayed\n";

    //accept
    while(true){
        int client_fd = accept(server_fd , nullptr ,nullptr);
        if(client_fd == -1){
            std::cout<<"accept failed\n";
            continue;
        }
        std::cout<<"client connected! fd:" <<client_fd<<"\n";
    
        //recv
        while(true){  
            char buffer[1024] = {};
            int bytes = recv(client_fd , buffer , sizeof(buffer) , 0);
            
            if(bytes <= 0){
                std::cout<<"client disconnected\n";
                break;
            }
            std::cout<<" received " << bytes << " bytes: " << buffer <<"\n";
            
            std::vector<std::string>cmd = parse_resp(std::string(buffer, bytes));
    
            std::string response;
            if(cmd.empty()){
                response = "-ERR empty command\r\n";
            }
            else if(cmd[0] == "PING"){
                response = "+PONG\r\n";
            }
            else if(cmd[0] == "SET" && cmd.size() >= 3){
                store.set(cmd[1] , cmd[2]);
                response = "+OK\r\n";
                wal << "SET" <<" "<< cmd[1] <<" " <<  cmd[2] <<"\n";
                wal.flush();
            }
            else if(cmd[0] == "GET" && cmd.size() >= 2){
                std::string val = store.get(cmd[1]);
    
                if(val != ""){
                    response = "$" + std::to_string(val.size()) + "\r\n" + val + "\r\n";
                } 
                else {
                    response = "$-1\r\n";
                }
            }
            else if(cmd[0] == "DEL" && cmd.size() >= 2){
                store.del(cmd[1]);
                response = "+OK\r\n";
    
                wal << "DEL" <<" " << cmd[1] << "\n";
                wal.flush();
            }
            else if(cmd[0] == "EXISTS" && cmd.size() >= 2){
                response = store.exists(cmd[1]) ? ":1\r\n" : ":0\r\n";
            }
            else if(cmd[0] == "EXPIRE" && cmd.size() >= 3){
                store.expire(cmd[1] , stoi(cmd[2]));
                response = ":1\r\n";
    
                wal << "EXPIRE" <<" "<< cmd[1] <<" " << cmd[2] << "\n";
                wal.flush();
            }
            else if(cmd[0] == "TTL" && cmd.size() >= 2){
                response = ":" + std::to_string(store.ttl(cmd[1])) + "\r\n";
            }
            else{
                response = "-ERR unknown command\r\n";
            }
    
            send(client_fd, response.c_str(), response.size(), 0);
        }
        close(client_fd);
    }
    
    close(server_fd);
    return 0;
}
