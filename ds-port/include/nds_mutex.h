// Nintendo DS(i): single-threaded std::mutex and friends.
//
// The BlocksDS libstdc++ is built without gthreads, so <mutex> has no
// std::mutex. The game (and protobuf) only use mutexes to guard against
// threads the DS port never starts, so no-op locks are correct here.
// Force-included (-include nds_mutex.h) into the game and protobuf builds.
#pragma once
#include <mutex>
#if !defined(_GLIBCXX_HAS_GTHREADS)
namespace std {
struct mutex
{
    constexpr mutex() noexcept = default;
    mutex( const mutex & ) = delete;
    mutex & operator=( const mutex & ) = delete;
    void lock() {}
    bool try_lock() { return true; }
    void unlock() {}
};
struct recursive_mutex
{
    constexpr recursive_mutex() noexcept = default;
    recursive_mutex( const recursive_mutex & ) = delete;
    recursive_mutex & operator=( const recursive_mutex & ) = delete;
    void lock() {}
    bool try_lock() { return true; }
    void unlock() {}
};
}
#endif
