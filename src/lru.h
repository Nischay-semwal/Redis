#include <iostream> 
#include <string>
#include <list>
#include <unordered_map>
#include <chrono>
#pragma once

class LRUStore{
    public :
    int capacity;
    std::list<std::pair<std::string , std::string>>cache;
    std::unordered_map<
        std::string,std::list<std::pair<std::string , 
        std::string>>::iterator
    >store;
    std::unordered_map<
        std::string , 
        std::chrono::steady_clock::time_point
    >expiry;

    LRUStore(int capacity){
        this->capacity = capacity;
    }

    void set(const std::string& key , const std::string& value){
        auto it = store.find(key);  

        if(it != store.end()){
            cache.erase(it->second);
            store.erase(it);
        }
        
        cache.push_front({key , value});
        store[key] = cache.begin();

        if(cache.size() > capacity){
            std::string old_key = cache.back().first;
            store.erase(old_key);
            cache.pop_back();
        }
    }

    std::string get(const std::string& key){
        auto it = store.find(key);

        if(it == store.end()){
            return "";
        }
        
        std::string value = it->second->second;

        cache.splice(cache.begin() , cache , it->second);
        
        if(expiry.count(key)){
            if(std::chrono::steady_clock::now() > expiry[key]){
                del(key);
                expiry.erase(key);
                return "";
            }
        }
        return value;
    }

    void del(const std::string& key){
        auto it  = store.find(key);

        if(it == store.end()){
            return ;
        }

        cache.erase(it->second);
        store.erase(it);

    }

    bool exists(const std::string& key){
        auto it = store.find(key);

        if(it == store.end())
            return 0;
        
        return 1;
    }

    void expire(const std::string& key , int seconds){
        expiry[key] = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    }

    int ttl(const std::string& key){
        if(store.find(key) == store.end())
        return -2;

        if(expiry.find(key) == expiry.end())
        return -1;

        int remaining_time = std::chrono::duration_cast<std::chrono::seconds>(
            expiry[key] - std::chrono::steady_clock::now()
        ).count();

        return remaining_time;
    }
};

