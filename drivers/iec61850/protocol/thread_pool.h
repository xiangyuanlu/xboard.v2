//
// Created by a on 2022/5/5.
//
#include <mutex>
#include <queue>
#include <functional>
#include <thread>
#include <memory>
#include <condition_variable>
#include <atomic>
#include <iostream>

#ifndef SINGLE_CLASS_THREAD_POOL_H
#define SINGLE_CLASS_THREAD_POOL_H

namespace iec61850thread_pool{
    class thread_pool;
}

class iec61850thread_pool::thread_pool {
private:
    std::mutex mu; // protecting follows
    std::queue<std::function<void()>> taskQueue;
    std::condition_variable cv;
    bool is_end;

public:
    explicit thread_pool(uint32_t nthreads):is_end(false){
        while (nthreads--){
            std::thread([this, nthreads](){
                for(;;){
                    {
                        std::unique_lock<std::mutex> lk(mu);
                        // 1. 如果有屎
                        if ((is_end != true) && (!taskQueue.empty())) {
                            std::function<void()> task = std::move(taskQueue.front()); //消亡
                            taskQueue.pop();
                            lk.unlock();
                            std::cout<<"thread: "<<nthreads<<std::endl;
                            task();
                            lk.lock();
                        }
                        // 2. 如果结束
                        if(is_end == true){
                            break;
                        }
                        // 3.如果没屎
                        if(taskQueue.empty()){
                            cv.wait(lk); // 等待别人来唤醒
                        }
                    }
                }
            }).detach();
        }
    }

    ~thread_pool(){
        std::lock_guard<std::mutex> lk(mu);
        is_end = true;
        cv.notify_all();
    }

    template<class T>
    void emplace(T&& in){ //输入应该是个function
        {
            std::lock_guard<std::mutex> lk(mu);
            taskQueue.emplace(std::forward<T>(in));
        }
        cv.notify_one();
    }
};


#endif //SINGLE_CLASS_THREAD_POOL_H
