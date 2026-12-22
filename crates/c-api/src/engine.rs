use crate::wasm_config_t;
use wasmtime::Engine;

#[repr(C)]
#[derive(Clone)]
pub struct wasm_engine_t {
    pub(crate) engine: Engine,
}

wasmtime_c_api_macros::declare_own!(wasm_engine_t);

#[unsafe(no_mangle)]
pub extern "C" fn wasm_engine_new() -> Box<wasm_engine_t> {
    // Enable the `env_logger` crate since this is as good a place as any to
    // support some "top level initialization" for the C API. Almost all support
    // should go through this one way or another, so this ensures that
    // `RUST_LOG` should work reasonably well.
    //
    // Note that we `drop` the result here since this fails after the first
    // initialization attempt. We don't mind that though because this function
    // can be called multiple times, so we just ignore the result.
    #[cfg(feature = "logging")]
    drop(env_logger::try_init());

    Box::new(wasm_engine_t {
        engine: Engine::default(),
    })
}

#[unsafe(no_mangle)]
pub extern "C" fn wasm_engine_new_with_config(c: Box<wasm_config_t>) -> Option<Box<wasm_engine_t>> {
    #[cfg(feature = "logging")]
    drop(env_logger::try_init());

    let config = c.config;
    Some(Box::new(wasm_engine_t {
        engine: Engine::new(&config).ok()?,
    }))
}

// SAFETY: `wasmtime_engine_new` is a unique C API symbol matching its
// `extern "C"` declaration in `include/wasmtime/engine.h`;
// `MaybeUninit<*mut wasm_engine_t>` is `#[repr(transparent)]` over
// `*mut wasm_engine_t`, and `Box::into_raw` transfers ownership to the caller
// to be freed with `wasm_engine_delete`.
#[unsafe(no_mangle)]
pub extern "C" fn wasmtime_engine_new(
    c: Box<wasm_config_t>,
    ret: &mut std::mem::MaybeUninit<*mut wasm_engine_t>,
) -> Option<Box<crate::wasmtime_error_t>> {
    #[cfg(feature = "logging")]
    drop(env_logger::try_init());

    crate::handle_result(Engine::new(&c.config), |engine| {
        ret.write(Box::into_raw(Box::new(wasm_engine_t { engine })));
    })
}

#[unsafe(no_mangle)]
pub extern "C" fn wasmtime_engine_clone(engine: &wasm_engine_t) -> Box<wasm_engine_t> {
    Box::new(engine.clone())
}

#[unsafe(no_mangle)]
pub extern "C" fn wasmtime_engine_increment_epoch(engine: &wasm_engine_t) {
    engine.engine.increment_epoch();
}

#[unsafe(no_mangle)]
pub extern "C" fn wasmtime_engine_is_pulley(engine: &wasm_engine_t) -> bool {
    engine.engine.is_pulley()
}

/// # Safety
///
/// The caller must ensure that:
///
/// - If `len > 0`, `wasm` is non-null, valid for reads of `len` consecutive
///   initialized `u8` bytes within a single live allocated object,
///   `len <= isize::MAX as usize`, and the byte range is not mutated for the
///   duration of this call. (If `len == 0`, `wasm` may be null or dangling.)
/// - `ret` is a valid, properly aligned, non-aliasing out-parameter pointer;
///   its pointee need not be initialized on entry. On `None` (success), `ret`
///   is initialized to an owned `wasm_byte_vec_t` that the caller must release
///   with `wasm_byte_vec_delete`. On `Some(_)` (error), `ret` is left untouched.
// SAFETY: `wasmtime_engine_precompile_module` is a unique C API symbol matching
// its `extern "C"` declaration in `include/wasmtime/engine.h`; `MaybeUninit<T>`
// is `#[repr(transparent)]` over `#[repr(C)] wasm_byte_vec_t`.
#[unsafe(no_mangle)]
#[cfg(any(feature = "cranelift", feature = "winch"))]
pub unsafe extern "C" fn wasmtime_engine_precompile_module(
    engine: &wasm_engine_t,
    wasm: *const u8,
    len: usize,
    ret: &mut std::mem::MaybeUninit<crate::wasm_byte_vec_t>,
) -> Option<Box<crate::wasmtime_error_t>> {
    // SAFETY: If `len == 0`, `crate::slice_from_raw_parts` returns `&[]`
    // without dereferencing `wasm`. If `len > 0`, by this function's
    // `# Safety` contract, `wasm` is non-null, trivially aligned for `u8`,
    // valid for reads of `len` consecutive initialized bytes within a single
    // live allocation, `len <= isize::MAX as usize`, and not mutated for the
    // duration of this call. The resulting `&[u8]` is only read within this
    // call and does not escape.
    let bytes = unsafe { crate::slice_from_raw_parts(wasm, len) };
    let result = wasmtime::CodeBuilder::new(&engine.engine)
        .wasm_binary(bytes, None)
        .and_then(|builder| builder.compile_module_serialized());
    crate::handle_result(result, |buf| {
        ret.write(buf.into());
    })
}
