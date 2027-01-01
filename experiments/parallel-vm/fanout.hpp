#pragma once
#include <thread>
#include <mutex>
#include <condition_variable>
#include <memory>

// Every parser sees the same bytes, even if a file is concurrently modified.
// The leading consumer fetches the next block. At most 128 MiB of read-ahead.
struct Counts { uint64_t lines=0, declarations=0, total=0, checked=0; };
struct Broadcast {
    static constexpr unsigned window=32, bytes=4u<<20;
    std::ifstream file;
    unsigned n;
    std::mutex lock;
    std::condition_variable ready;
    std::array<std::shared_ptr<std::string>, window> ring;
    std::array<size_t, 4> next{};
    size_t end=0;
    bool cancelled=false, eof=false;
    Broadcast(const char* path, unsigned n):file(path,std::ios::binary),n(n){}
    void stop() {
        std::lock_guard guard(lock);
        cancelled=true;
        ready.notify_all();
    }
    std::shared_ptr<std::string> read(unsigned id) {
        std::unique_lock guard(lock);
        ready.wait(guard,[&]{
            return cancelled || next[id]<end || eof ||
                end-*std::min_element(next.begin(),next.begin()+n)<window;
        });
        if (cancelled) throw std::runtime_error("peer stopped");
        if (next[id]==end) {
            if (eof) return {};
            auto buf=std::make_shared<std::string>(bytes,'\0');
            file.read(buf->data(),bytes);
            if (file.bad() || (file.fail() && !file.eof())) throw std::runtime_error("read error");
            eof=file.eof();
            if (file.gcount()==0) { ready.notify_all(); return {}; }
            buf->resize(file.gcount());
            ring[end++%window]=std::move(buf);
        }
        auto block=ring[next[id]++%window];
        ready.notify_all();
        return block;
    }
};
struct Cursor: std::streambuf {
    Broadcast* source;
    unsigned id;
    std::shared_ptr<std::string> block;
    Cursor(Broadcast* b,unsigned w):source(b),id(w){}
    int_type underflow() override {
        block=source->read(id);
        if (!block) return traits_type::eof();
        auto start=block->data();
        setg(start,start,start+block->size());
        return traits_type::to_int_type(*start);
    }
};
