#pragma once
#include <vector>
#include <string>
#include <iostream>

std::vector<std::string>parse_resp(const std::string& raw){
    int n = raw.size();    
    std::vector<std::string>value;

    int i = 0 ;
    while(i < n){
        if(raw[i] == '\r' || raw[i] == '\n'){
            i++;
            continue;
        }

        if(raw[i] == '$'){
            i++;
            std::string temp = "";
            
            while(i < n && raw[i] != '\r'){
                temp.push_back(raw[i]);
                i++;
            }

            int len = stoi(temp);

            while(i < n && raw[i] != '\n'){
                i++;
            }

            i++;
            value.push_back(raw.substr(i , len));

            i += len;
        }
        
        i++;
    }

    return value;
}
