#pragma once
#include <cstdint>
#include <cstddef>
#include <memory>
namespace texmat {
struct TxmpOpaque;
struct TxmpReply {uint32_t ok,revision;uint64_t spent_uJ;uint32_t edges,visited,saturated;};
extern "C" TxmpOpaque* rugid_txmp_open(const uint8_t*,size_t,uint32_t,uint32_t);
extern "C" TxmpReply rugid_txmp_hit(TxmpOpaque*,uint32_t,uint32_t,uint64_t,uint16_t);
extern "C" size_t rugid_txmp_sparse_edges(const TxmpOpaque*,uint16_t*,size_t);
extern "C" void rugid_txmp_drop(TxmpOpaque*);
struct TxmpDrop {void operator()(TxmpOpaque* a)const{rugid_txmp_drop(a);}};
class MorphologyState {
 std::unique_ptr<TxmpOpaque,TxmpDrop> ram{};
public:
 bool bind(const uint8_t* cooked,size_t bytes,uint32_t opticalPage,uint32_t opticalCrc){
   std::unique_ptr<TxmpOpaque,TxmpDrop> staged(rugid_txmp_open(cooked,bytes,opticalPage,opticalCrc));
   if(!staged)return false;
   ram=std::move(staged);return true;
 }
 TxmpReply impact(uint32_t x_mm,uint32_t y_mm,uint64_t availableContact_uJ,uint16_t max=128){
   return rugid_txmp_hit(ram.get(),x_mm,y_mm,availableContact_uJ,max);
 }
 size_t sparse(uint16_t* out=nullptr,size_t cap=0) const{return rugid_txmp_sparse_edges(ram.get(),out,cap);}
};
}
