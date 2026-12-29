#include <furniture-material.hpp>
#include <cassert>
#include <iostream>
int main(){
 unsigned checks=0;
 for(unsigned i=0;i<256;i++){
   auto r=teef_furniture::Role(i);const auto*b=teef_furniture::find(r);
   assert(teef_furniture::page(r)==(b?b->page:255));++checks;
   for(unsigned p=0;p<256;p++){assert(teef_furniture::valid(r,p)==bool(b&&b->prop==p));++checks;}
 }
 std::cout<<"role ABI equivalent input checks="<<checks<<" all 256 role tags and 256 prop values\n";
}
