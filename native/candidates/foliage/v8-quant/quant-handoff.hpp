#pragma once
#include <mutex>
#include <condition_variable>
#include <exception>
#include <stdexcept>
#include <cstddef>
// Per-build SPSC protocol; publish/consume in canonical leaf order.
// Slots are reused only after the consumer has finished their entire prior block.
struct QuantHandoff {
 static constexpr size_t block=4096, slots=2*block, mask=slots-1;
 std::mutex m;
 std::condition_variable cv;
 size_t ready=0, retired=0;
 bool stopped=false;
 std::exception_ptr error;
 bool acquire(size_t begin){
  std::unique_lock<std::mutex> l(m);
  cv.wait(l,[&]{return stopped||(begin<slots||retired>=begin-slots+block);});
  return !stopped;
 }
 void publish(size_t end){
  {std::lock_guard<std::mutex> l(m); if(!stopped)ready=end;}
  cv.notify_all();
 }
 void await(size_t end){
  std::unique_lock<std::mutex> l(m);
  cv.wait(l,[&]{return error||stopped||ready>=end;});
  if(error)std::rethrow_exception(error);
  if(stopped)throw std::runtime_error("quant handoff stopped");
 }
 void release(size_t end){
  {std::lock_guard<std::mutex> l(m);retired=end;}
  cv.notify_all();
 }
 void fail(std::exception_ptr p){
  {std::lock_guard<std::mutex> l(m);error=p;stopped=true;}
  cv.notify_all();
 }
 void cancel(){
  {std::lock_guard<std::mutex> l(m);stopped=true;}
  cv.notify_all();
 }
};
