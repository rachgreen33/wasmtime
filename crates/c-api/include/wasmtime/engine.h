/**
 * \file wasmtime/engine.h
 *
 * Wasmtime-specific extensions to #wasm_engine_t.
 */

#ifndef WASMTIME_ENGINE_H
#define WASMTIME_ENGINE_H

#include <wasm.h>
#include <wasmtime/conf.h>
#include <wasmtime/error.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * \brief Creates a new #wasm_engine_t with the specified configuration,
 * returning an error if configuration validation fails (for example, an
 * unsupported target triple).
 *
 * This function always takes ownership of `config` (whether it succeeds or
 * fails).
 *
 * On success this function returns `NULL` and initializes `ret` to an owned
 * #wasm_engine_t that the caller must release with #wasm_engine_delete.
 * On error this function leaves `ret` untouched and returns a non-`NULL`
 * #wasmtime_error_t that the caller must release with #wasmtime_error_delete.
 *
 * For more information see the Rust documentation at
 * https://docs.wasmtime.dev/api/wasmtime/struct.Engine.html#method.new.
 */
WASM_API_EXTERN wasmtime_error_t *wasmtime_engine_new(wasm_config_t *config,
                                                      wasm_engine_t **ret);

/**
 * \brief Create a new reference to the same underlying engine.
 *
 * This function clones the reference-counted pointer to the internal object,
 * and must be freed using #wasm_engine_delete.
 */
WASM_API_EXTERN wasm_engine_t *
wasmtime_engine_clone(const wasm_engine_t *engine);

/**
 * \brief Increments the engine-local epoch variable.
 *
 * This function will increment the engine's current epoch which can be used to
 * force WebAssembly code to trap if the current epoch goes beyond the
 * #wasmtime_store_t configured epoch deadline.
 *
 * This function is safe to call from any thread, and it is also
 * async-signal-safe.
 *
 * See also #wasmtime_config_epoch_interruption_set.
 */
WASM_API_EXTERN void
wasmtime_engine_increment_epoch(const wasm_engine_t *engine);

/**
 * \brief Returns whether this engine is using the Pulley interpreter to execute
 * WebAssembly code.
 */
WASM_API_EXTERN bool wasmtime_engine_is_pulley(const wasm_engine_t *engine);

#ifdef WASMTIME_FEATURE_COMPILER
/**
 * \brief Ahead-of-time (AoT) compiles a WebAssembly binary into serialized
 * `.cwasm` ELF bytes without requiring the engine's target architecture to
 * match the native host.
 *
 * Only binary WebAssembly input is accepted (WAT text is rejected, unlike
 * Rust's `Engine::precompile_module`).
 *
 * On success this function returns `NULL` and initializes `ret` to an owned
 * #wasm_byte_vec_t that the caller must release with #wasm_byte_vec_delete.
 * On error this function leaves `ret` untouched and returns a non-`NULL`
 * #wasmtime_error_t that the caller must release with #wasmtime_error_delete.
 *
 * For more information see the Rust documentation at
 * https://docs.wasmtime.dev/api/wasmtime/struct.Engine.html#method.precompile_module.
 */
WASM_API_EXTERN wasmtime_error_t *
wasmtime_engine_precompile_module(const wasm_engine_t *engine,
                                  const uint8_t *wasm, size_t wasm_len,
                                  wasm_byte_vec_t *ret);
#endif // WASMTIME_FEATURE_COMPILER

#ifdef __cplusplus
} // extern "C"
#endif

#endif // WASMTIME_ENGINE_H
