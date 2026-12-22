/**
 * \file wasmtime/engine.hh
 */

#ifndef WASMTIME_ENGINE_HH
#define WASMTIME_ENGINE_HH

#include <cstdlib>
#include <memory>
#include <vector>
#include <wasmtime/conf.h>
#include <wasmtime/config.hh>
#include <wasmtime/engine.h>
#include <wasmtime/error.hh>
#include <wasmtime/helpers.hh>
#include <wasmtime/span.hh>

namespace wasmtime {

/**
 * \brief Global compilation state in Wasmtime.
 *
 * Created with either default configuration or with a specified instance of
 * configuration, an `Engine` is used as an umbrella "session" for all other
 * operations in Wasmtime.
 */
class Engine {
/// bridging wasm.h vs wasmtime.h conventions
#define wasm_engine_clone wasmtime_engine_clone
  WASMTIME_CLONE_WRAPPER(Engine, wasm_engine);
#undef wasm_engine_clone

  /// \brief Creates an engine with default compilation settings.
  Engine() : ptr(wasm_engine_new()) {}
  /// \brief Creates an engine with the specified compilation settings.
  ///
  /// Aborts the process if the configuration is invalid.
  explicit Engine(Config config)
      : ptr(wasm_engine_new_with_config(config.capi_release())) {
    if (!ptr) {
      std::abort();
    }
  }

  /// \brief Creates an engine with the specified compilation settings,
  /// returning an error instead of aborting if configuration validation fails.
  ///
  /// https://docs.wasmtime.dev/api/wasmtime/struct.Engine.html#method.new
  static Result<Engine> create(Config config) {
    wasm_engine_t *ret = nullptr;
    auto *error = wasmtime_engine_new(config.capi_release(), &ret);
    if (error != nullptr) {
      return Error(error);
    }
    return Engine(ret);
  }

  /// \brief Increments the current epoch which may result in interrupting
  /// currently executing WebAssembly in connected stores if the epoch is now
  /// beyond the configured threshold.
  void increment_epoch() const { wasmtime_engine_increment_epoch(ptr.get()); }

  /// \brief Returns whether this engine is using Pulley for execution.
  bool is_pulley() const { return wasmtime_engine_is_pulley(ptr.get()); }

#ifdef WASMTIME_FEATURE_COMPILER
  /// \brief Compiles a WebAssembly binary directly to serialized `.cwasm` bytes
  /// without checking native host compatibility (supports cross-compilation).
  ///
  /// Only binary WebAssembly input is accepted (WAT text is rejected, unlike
  /// Rust's `Engine::precompile_module`).
  ///
  /// https://docs.wasmtime.dev/api/wasmtime/struct.Engine.html#method.precompile_module
  Result<std::vector<uint8_t>>
  precompile_module(Span<const uint8_t> wasm) const {
    wasm_byte_vec_t bytes{};
    auto *error = wasmtime_engine_precompile_module(ptr.get(), wasm.data(),
                                                    wasm.size(), &bytes);
    if (error != nullptr) {
      return Error(error);
    }
    std::vector<uint8_t> ret;
    // NOLINTNEXTLINE
    Span<uint8_t> raw(reinterpret_cast<uint8_t *>(bytes.data), bytes.size);
    ret.assign(raw.begin(), raw.end());
    wasm_byte_vec_delete(&bytes);
    return ret;
  }
#endif // WASMTIME_FEATURE_COMPILER
};

} // namespace wasmtime

#endif // WASMTIME_ENGINE_HH
