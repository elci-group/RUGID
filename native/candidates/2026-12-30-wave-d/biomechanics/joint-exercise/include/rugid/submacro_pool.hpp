#pragma once
#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <mutex>
#include <memory>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>
namespace rugid_submacro {
// Persistent, synchronous, statically partitioned executor. The calling thread
// owns lane zero. A completed call is a barrier; no task outlives its closure.
// Intentionally single-dispatch: overlapping use is rejected, never interleaved.
class Pool {
 using Fn=void(*)(void*,std::size_t,std::size_t,unsigned);
 std::mutex use_,mu_;std::condition_variable go_,done_;
 std::vector<std::thread> threads_;std::array<std::exception_ptr,32> errors_{};
 unsigned lanes_,left_=0;std::size_t count_=0;unsigned long long generation_=0;
 bool stop_=false;void* user_=nullptr;Fn fn_=nullptr;
 static std::size_t split(std::size_t n,unsigned j,unsigned lanes) noexcept {
   return (n/lanes)*j+(n%lanes)*j/lanes;
 }
 void work(unsigned j) noexcept {
   unsigned long long observed=0;std::unique_lock<std::mutex> g(mu_);
   for(;;){
     go_.wait(g,[&]{return stop_||generation_!=observed;});if(stop_)return;
     observed=generation_;const auto len=count_;const auto fun=fn_;auto* arg=user_;
     g.unlock();try{fun(arg,split(len,j,lanes_),split(len,j+1,lanes_),j);}catch(...){errors_[j]=std::current_exception();}
     g.lock();if(!--left_)done_.notify_one();
   }
 }
 void halt() noexcept {
   {std::lock_guard<std::mutex> g(mu_);stop_=true;}go_.notify_all();
   for(auto& t:threads_)if(t.joinable())t.join();
 }
 public:
 explicit Pool(unsigned lanes):lanes_(lanes){
   if(lanes<1||lanes>32)throw std::invalid_argument("pool lanes");
   threads_.reserve(lanes-1);try{for(unsigned i=1;i<lanes;++i)threads_.emplace_back([this,i]{work(i);});}catch(...){halt();throw;}
 }
 Pool(const Pool&)=delete;Pool& operator=(const Pool&)=delete;~Pool(){halt();}
 unsigned lanes()const{return lanes_;}
 template<class F>void run(std::size_t n,F&& f){
   std::unique_lock<std::mutex> ownership(use_,std::try_to_lock);
   if(!ownership)throw std::logic_error("pool already in use");
   if(!n)return;
   if(lanes_==1||n<128){f(0,n,0);return;} // tiny dispatches avoid thread wakeup
   auto invoke=[&f](std::size_t a,std::size_t b,unsigned j){f(a,b,j);};
   {std::lock_guard<std::mutex> g(mu_);errors_.fill(nullptr);left_=lanes_-1;count_=n;user_=&invoke;
    fn_=[](void* p,std::size_t a,std::size_t b,unsigned j){(*static_cast<decltype(invoke)*>(p))(a,b,j);};++generation_;}
   go_.notify_all();try{f(0,n/lanes_,0);}catch(...){errors_[0]=std::current_exception();}
   {std::unique_lock<std::mutex> g(mu_);done_.wait(g,[&]{return !left_;});fn_=nullptr;user_=nullptr;}
   for(unsigned i=0;i<lanes_;++i)if(errors_[i])std::rethrow_exception(errors_[i]);
 }
};
}
