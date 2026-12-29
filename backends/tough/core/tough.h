#ifndef RUGID_TOUGH_H_INCLUDED
#define RUGID_TOUGH_H_INCLUDED
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define RT_ABI_V1 UINT32_C(0x00010000)
enum RtMeshStatus { RT_OK=0, RT_INVALID_SIZE=1, RT_NULL=2, RT_NONFINITE=3, RT_INDEX=4 };
uint32_t rt_abi_version(void);
/* Read-only borrowed spans, valid for the duration of the call. LE XYZ/UV
 * with five IEEE-754 binary32 scalars per vertex, then an LE u16 index span. */
int32_t rt_validate_mesh(const uint8_t* vertices, uint32_t vertex_bytes,
                         const uint8_t* indices, uint32_t index_bytes);
#ifdef __cplusplus
}
#endif
#endif
