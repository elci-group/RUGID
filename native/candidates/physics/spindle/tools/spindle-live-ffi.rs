//! C ABI for the flag fixture, linked only in the TEEF native showcase.
#[path = "../src/physics/spindle.rs"]
mod spindle;
use spindle::fixture::{FRAMES, PER_FRAME, settle, weather};
use spindle::{Flag, POLYESTER_FLAG, STEP_SEC, Vec3};

const VERTICES: usize = 49 * 33;
pub struct Live {
    inner: Flag,
    next: usize,
}

#[unsafe(no_mangle)]
pub extern "C" fn rugid_spindle_flag_new() -> *mut Live {
    let Ok(mut cloth) = Flag::new(49, 33, 1.5, 1., POLYESTER_FLAG) else {
        return std::ptr::null_mut();
    };
    settle(&mut cloth);
    Box::into_raw(Box::new(Live {
        inner: cloth,
        next: 0,
    }))
}

/// # Safety
/// `handle` must be created by this ABI and exclusively borrowed for this call.
/// `xyz` must be live and writable for `count` Vec3s, and `out_weather` for four
/// floats. The buffers must be aligned and may not alias one another or the handle.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rugid_spindle_flag_advance(
    handle: *mut Live,
    frame: usize,
    xyz: *mut Vec3,
    count: usize,
    out_weather: *mut f32,
) -> bool {
    if handle.is_null()
        || xyz.is_null()
        || out_weather.is_null()
        || count != VERTICES
        || frame >= FRAMES
    {
        return false;
    }
    let live = unsafe { &mut *handle };
    if frame < live.next {
        return false;
    }
    let mut w = spindle::Weather::still();
    while live.next <= frame {
        for sub in 0..PER_FRAME {
            w = weather((live.next * PER_FRAME + sub) as f32 * STEP_SEC, true);
            if live.inner.step(w).is_err() {
                return false;
            }
        }
        live.next += 1;
    }
    let vertices = unsafe { std::slice::from_raw_parts_mut(xyz, count) };
    if live.inner.read_vertices(vertices).is_err() {
        return false;
    }
    let meta = unsafe { std::slice::from_raw_parts_mut(out_weather, 4) };
    meta.copy_from_slice(&[live.inner.wet(), w.rain_mm_h, w.wind_m_s.0, w.wind_m_s.2]);
    true
}

/// # Safety
/// `handle` must have been returned by new and not used after this call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rugid_spindle_flag_free(handle: *mut Live) {
    if !handle.is_null() {
        drop(unsafe { Box::from_raw(handle) });
    }
}
