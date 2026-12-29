#![no_std]
//! Baseline immutable XYZ/UV + u16 triangle-list validation, no device access.

pub const ABI: u32 = 0x0001_0000;
pub const STRIDE: usize = 20;
pub const MAX_VERTICES: usize = 65_535;
pub const MAX_INDICES: usize = 3 * MAX_VERTICES;

#[repr(i32)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Status { Ok=0, InvalidSize=1, Null=2, NonFinite=3, Index=4 }
fn size_ok(v: usize,i: usize)->bool{
    v>=STRIDE*3 && v<=MAX_VERTICES*STRIDE && v%STRIDE==0 &&
    i>=6 && i<=MAX_INDICES*2 && i%6==0
}
pub fn validate(vertices: &[u8], indices: &[u8]) -> Status {
    if !size_ok(vertices.len(),indices.len()) { return Status::InvalidSize; }
    for x in vertices.chunks_exact(4) {
        let v=u32::from_le_bytes([x[0],x[1],x[2],x[3]]);
        if (v & 0x7f80_0000) == 0x7f80_0000 {return Status::NonFinite;}
    }
    for x in indices.chunks_exact(2) {
        if usize::from(u16::from_le_bytes([x[0],x[1]]))>=vertices.len()/STRIDE {return Status::Index;}
    }
    Status::Ok
}

#[no_mangle]
pub extern "C" fn rt_abi_version() -> u32 { ABI }

/// # Safety
/// Each non-null pointer must refer to readable initialized storage of the
/// supplied byte length and that storage must not change during the call.
/// Inputs are consumed immediately and never retained or mutated.
#[no_mangle]
pub unsafe extern "C" fn rt_validate_mesh(v:*const u8,v_len:u32,i:*const u8,i_len:u32)->i32{
    if !size_ok(v_len as usize,i_len as usize){return Status::InvalidSize as i32;}
    if v.is_null()||i.is_null(){return Status::Null as i32;}
    validate(unsafe{core::slice::from_raw_parts(v,v_len as usize)},
             unsafe{core::slice::from_raw_parts(i,i_len as usize)}) as i32
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn valid_and_partial(){
       let v=[0;60]; let i=[0,0,1,0,2,0];
       assert_eq!(validate(&v,&i),Status::Ok);
       assert_eq!(validate(&v[..59],&i),Status::InvalidSize);
       assert_eq!(validate(&v,&i[..5]),Status::InvalidSize);
    }
    #[test] fn invalid_float_and_index(){
       let mut v=[0;60]; let i=[0,0,1,0,3,0];
       assert_eq!(validate(&v,&i),Status::Index);
       v[16..20].copy_from_slice(&f32::INFINITY.to_le_bytes());
       assert_eq!(validate(&v,&i),Status::NonFinite);
       v[16..20].copy_from_slice(&f32::NAN.to_le_bytes());
       assert_eq!(validate(&v,&i),Status::NonFinite);
    }
    #[test] fn ffi_refuses_null_and_truncation_before_dereference(){
       let null=core::ptr::null();
       assert_eq!(unsafe{rt_validate_mesh(null,u32::MAX,null,6)},Status::InvalidSize as i32);
       assert_eq!(unsafe{rt_validate_mesh(null,60,null,6)},Status::Null as i32);
       assert_eq!(rt_abi_version(),0x00010000);
    }
}
