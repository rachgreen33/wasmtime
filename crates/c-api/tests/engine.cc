#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include <wasmtime/engine.hh>
#include <wasmtime/module.hh>
#include <wasmtime/wat.hh>

#include <gtest/gtest.h>

using namespace wasmtime;

namespace {

#ifdef WASMTIME_FEATURE_COMPILER
std::vector<uint8_t> minimal_wasm_binary() {
  auto wasm = wat2wasm(R"wat(
    (module
      (func (export "add") (param i32 i32) (result i32)
        local.get 0
        local.get 1
        i32.add))
  )wat");
  EXPECT_TRUE(wasm);
  return wasm.ok();
}

#ifdef WASMTIME_FEATURE_ALL_ARCH
constexpr uint16_t kElfMachineX8664 = 62;
constexpr uint16_t kElfMachineAarch64 = 183;

uint16_t read_elf_machine(const std::vector<uint8_t> &elf) {
  return static_cast<uint16_t>(elf[18]) | (static_cast<uint16_t>(elf[19]) << 8);
}
#endif // WASMTIME_FEATURE_ALL_ARCH
#endif // WASMTIME_FEATURE_COMPILER

} // namespace

TEST(Engine, Simple) {
  Engine engine;
  engine = Engine(Config());
  engine.increment_epoch();

  Engine engine2 = engine;
  engine2 = Engine();
  engine.is_pulley();
}

TEST(Engine, InvalidConfig) {
  wasm_config_t *config = wasm_config_new();
  wasmtime_config_cranelift_flag_set(config, "no_such_flag", "true");
  EXPECT_EQ(wasm_engine_new_with_config(config), nullptr);
}

TEST(Engine, CreateRejectsUnsupportedTargetTriple) {
  Config config;
  ASSERT_TRUE(config.target("wasm32-unknown-unknown"));
  auto engine = Engine::create(std::move(config));
  EXPECT_FALSE(engine);
}

#ifdef WASMTIME_FEATURE_COMPILER
TEST(Engine, PrecompileModule) {
  const std::vector<uint8_t> wasm = minimal_wasm_binary();
  Engine engine;
  auto cwasm = engine.precompile_module(wasm);
  ASSERT_TRUE(cwasm) << cwasm.err().message();
  ASSERT_GE(cwasm.ok_ref().size(), 4u);
  EXPECT_EQ(cwasm.ok_ref()[0], 0x7f);
  EXPECT_EQ(cwasm.ok_ref()[1], 'E');
  EXPECT_EQ(cwasm.ok_ref()[2], 'L');
  EXPECT_EQ(cwasm.ok_ref()[3], 'F');

  auto deserialized = Module::deserialize(engine, cwasm.ok_ref());
  EXPECT_TRUE(deserialized) << deserialized.err().message();
}

#ifdef WASMTIME_FEATURE_ALL_ARCH
TEST(Engine, PrecompileModuleCrossCompilesToX86AndAarch64) {
  const std::vector<uint8_t> wasm = minimal_wasm_binary();

  Config x86_config;
  ASSERT_TRUE(x86_config.target("x86_64-unknown-linux-gnu"));
  auto x86_engine = Engine::create(std::move(x86_config));
  ASSERT_TRUE(x86_engine) << x86_engine.err().message();
  auto x86_cwasm = x86_engine.ok_ref().precompile_module(wasm);
  ASSERT_TRUE(x86_cwasm) << x86_cwasm.err().message();
  ASSERT_GE(x86_cwasm.ok_ref().size(), 20u);
  EXPECT_EQ(x86_cwasm.ok_ref()[0], 0x7f);
  EXPECT_EQ(x86_cwasm.ok_ref()[1], 'E');
  EXPECT_EQ(x86_cwasm.ok_ref()[2], 'L');
  EXPECT_EQ(x86_cwasm.ok_ref()[3], 'F');
  EXPECT_EQ(read_elf_machine(x86_cwasm.ok_ref()), kElfMachineX8664);

  Config arm_config;
  ASSERT_TRUE(arm_config.target("aarch64-unknown-linux-gnu"));
  auto arm_engine = Engine::create(std::move(arm_config));
  ASSERT_TRUE(arm_engine) << arm_engine.err().message();
  auto arm_cwasm = arm_engine.ok_ref().precompile_module(wasm);
  ASSERT_TRUE(arm_cwasm) << arm_cwasm.err().message();
  ASSERT_GE(arm_cwasm.ok_ref().size(), 20u);
  EXPECT_EQ(arm_cwasm.ok_ref()[0], 0x7f);
  EXPECT_EQ(arm_cwasm.ok_ref()[1], 'E');
  EXPECT_EQ(arm_cwasm.ok_ref()[2], 'L');
  EXPECT_EQ(arm_cwasm.ok_ref()[3], 'F');
  EXPECT_EQ(read_elf_machine(arm_cwasm.ok_ref()), kElfMachineAarch64);
}

#if defined(__linux__) && (defined(__x86_64__) || defined(__aarch64__))
TEST(Engine, PrecompileModuleOutputDeserializesOnHostEngine) {
#if defined(__x86_64__)
  constexpr const char *kHostTriple = "x86_64-unknown-linux-gnu";
  constexpr const char *kOtherTriple = "aarch64-unknown-linux-gnu";
#else
  constexpr const char *kHostTriple = "aarch64-unknown-linux-gnu";
  constexpr const char *kOtherTriple = "x86_64-unknown-linux-gnu";
#endif
  const std::vector<uint8_t> wasm = minimal_wasm_binary();

  Config host_config;
  ASSERT_TRUE(host_config.target(kHostTriple));
  auto host_target_engine = Engine::create(std::move(host_config));
  ASSERT_TRUE(host_target_engine) << host_target_engine.err().message();
  auto host_cwasm = host_target_engine.ok_ref().precompile_module(wasm);
  ASSERT_TRUE(host_cwasm) << host_cwasm.err().message();

  Config other_config;
  ASSERT_TRUE(other_config.target(kOtherTriple));
  auto other_target_engine = Engine::create(std::move(other_config));
  ASSERT_TRUE(other_target_engine) << other_target_engine.err().message();
  auto other_cwasm = other_target_engine.ok_ref().precompile_module(wasm);
  ASSERT_TRUE(other_cwasm) << other_cwasm.err().message();

  Engine host_engine;
  auto deserialized = Module::deserialize(host_engine, host_cwasm.ok_ref());
  EXPECT_TRUE(deserialized) << deserialized.err().message();

  auto other_deserialized =
      Module::deserialize(host_engine, other_cwasm.ok_ref());
  EXPECT_FALSE(other_deserialized);
}
#endif
#endif // WASMTIME_FEATURE_ALL_ARCH

TEST(Engine, PrecompileModuleRejectsInvalidInputs) {
  Engine engine;

  std::string wat = "(module)";
  std::vector<uint8_t> wat_bytes(wat.begin(), wat.end());
  EXPECT_FALSE(engine.precompile_module(wat_bytes));

  std::vector<uint8_t> bad_wasm = {0x00, 0x61, 0x73, 0x6d, 0xff};
  EXPECT_FALSE(engine.precompile_module(bad_wasm));

  Span<const uint8_t> empty(static_cast<const uint8_t *>(nullptr), 0);
  EXPECT_FALSE(engine.precompile_module(empty));
}
#endif // WASMTIME_FEATURE_COMPILER
