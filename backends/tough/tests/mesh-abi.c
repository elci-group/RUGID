#include "../core/tough.h"
#include <stdio.h>
#include <string.h>
static int want(int32_t got,int32_t expected){
    if(got==expected)return 1;
    fprintf(stderr,"C ABI expected %d got %d\n",expected,got);return 0;
}
int main(void){
    uint8_t vertices[60]={0};
    uint8_t good[6]={0,0,1,0,2,0}, bad[6]={0,0,1,0,3,0};
    if(rt_abi_version()!=RT_ABI_V1 ||
       !want(rt_validate_mesh(vertices,sizeof(vertices),good,sizeof(good)),RT_OK) ||
       !want(rt_validate_mesh(vertices,sizeof(vertices),bad,sizeof(bad)),RT_INDEX) ||
       !want(rt_validate_mesh(NULL,sizeof(vertices),good,sizeof(good)),RT_NULL) ||
       !want(rt_validate_mesh(vertices,59,good,sizeof(good)),RT_INVALID_SIZE))return 1;
    vertices[2]=0x80;vertices[3]=0x7f; /* IEEE 754 +infinity */
    if(!want(rt_validate_mesh(vertices,sizeof(vertices),good,sizeof(good)),RT_NONFINITE))return 1;
    puts("C ABI version and 5 Rust mesh-validation outcomes passed.");
    return 0;
}
