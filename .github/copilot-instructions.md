# NS-3 Coding Instructions for AI Agents

## Project Overview

ns-3 is a modular, discrete-event network simulator for research and education, written in C++ with Python bindings. The codebase uses **CMake** (not Make) as the build system with a custom `./ns3` wrapper that provides a Waf-like API. All simulations are **single-threaded by default** with limited MPI support for parallelization.

## Architecture Essentials

### Module Structure (Key Pattern)

Every module in `src/*/` follows this strict layout:

```
src/module-name/
├── model/          # Core abstractions (*.cc + *.h)
├── helper/         # Convenience factories & setup utilities (*.cc + *.h)
├── examples/       # Runnable examples + CMakeLists.txt
├── test/           # Unit/integration tests (*.cc)
│   └── examples-to-run.py  # Smoke test configuration
├── doc/            # ReStructuredText module documentation (.rst)
└── CMakeLists.txt  # Module build configuration
```

**Critical dependency rule:** All modules depend on `core`. Most depend on `network`. Module dependencies are declared in module-level `CMakeLists.txt` via `LIBRARIES_TO_LINK`, NOT implicitly through includes.

### Data Flow Pattern

```
Application Layer (e.g., PeriodicSender)
    ↓ (via NetDevice)
Network Device (e.g., LoraNetDevice)
    ↓ (via PHY/Channel)
Physical Layer (e.g., LoraPhy)
    ↓ (via LoraChannel)
Propagation (loss models, fading)
    ↓ (to other devices)
Receiver PHY → NetDevice → Application
```

Model classes represent protocol/hardware layers. **Helpers** (e.g., `LoraHelper`, `LoraPhyHelper`) instantiate and configure models with sensible defaults—always prefer helpers over direct instantiation in examples.

### Namespace Usage

- Core ns-3 types live in `ns3::` (implicit with `using namespace ns3`)
- Module-specific types in `ns3::modulename::` or (for LoRaWAN) `ns3::lorawan::`
- Examples often use `using namespace lorawan` for brevity

## Build & Test Workflow

### Configuration & Building

```bash
# Enable tests and examples (required for CI/development)
./ns3 configure --enable-tests --enable-examples [--enable-modules module-name]

# Build everything (uses cmake-cache/ directory, binaries in build/)
./ns3 build

# Build specific module only (faster iteration)
./ns3 build examples/lorawan
```

**Config caching:** The `.lock-ns3_*_build` file stores build state. Delete it if facing stale configuration issues.

### Testing

```bash
# Run all tests (reads from test-runner built in utils/)
./test.py

# Run a single test suite
./test.py --suite=lorawan-device-test

# Run example as smoke test
./test.py --example=examples/lorawan/adr-example

# Run with valgrind (memory checking)
./test.py --valgrind --suite=lorawan-device-test
```

The test framework uses `NS_LOG_*` environment variables for debug output. Tests are discovered in `src/*/test/examples-to-run.py` and built as suites in the test-runner executable.

## Code Patterns & Conventions

### Smart Pointers (Ptr<>) — Always Use

```cpp
// Correct: Reference-counted smart pointers
Ptr<LoraNetDevice> device = Create<LoraNetDevice>();
Ptr<Node> node = CreateObject<Node>();  // For class hierarchies

// Never: Raw pointers for ns-3 objects
LoraNetDevice* device = new LoraNetDevice();  // WRONG
```

**Key rule:** Any class inheriting from `Object` must use `Ptr<>`. This is non-negotiable for memory safety and callback management.

### Callbacks & Tracing

ns-3 uses a callback system for event notification and tracing:

```cpp
// Defining a callback signature in model class
typedef Callback<void, uint8_t, uint8_t> DataRateChangeCallback;

// Invoking callbacks in methods
if (!m_dataRateChangeCallback.IsNull())
    m_dataRateChangeCallback(oldDr, newDr);

// Connecting callbacks in helpers
device->TraceConnectWithoutContext("DataRateChange", 
    MakeCallback(&OnDataRateChange));
```

Pattern: Callbacks enable loose coupling between layers. Helpers connect callbacks; models never know about specific handlers.

### Attributes & Configuration

Classes expose configuration through the attribute system:

```cpp
// In model/lora-device.cc:
TypeId LoraNetDevice::GetTypeId()
{
    static TypeId tid = TypeId("ns3::LoraNetDevice")
        .SetParent<NetDevice>()
        .AddAttribute("SendErrorModel", 
            "...", 
            PointerValue(),
            MakePointerAccessor(&LoraNetDevice::m_errorModel),
            MakePointerChecker<ErrorModel>())
        ;
    return tid;
}
```

Attributes allow runtime configuration without code changes. Always add them for tuneable parameters.

### Helper Pattern (Essential)

Helpers configure complex setups with defaults:

```cpp
// In helper/lora-phy-helper.cc
Ptr<LoraPhy> LoraPhyHelper::Create(Ptr<Node> node, Ptr<NetDevice> device)
{
    // Create and configure PHY with helper's stored configuration
    Ptr<LoraPhy> phy = CreateObject<EndDeviceLoraPhy>();
    phy->SetAttribute("Frequency", DoubleValue(868e6));  // EU default
    // ... more setup
    return phy;
}
```

**Convention:** Helpers hold configuration state and return fully-wired objects. Never expose raw object creation to users—always use helpers.

### C++ Code Style (clang-format enforced)

File `.clang-format` enforces:
- **100-char line limit** (strict)
- Microsoft style (`BasedOnStyle: Microsoft`)
- `Ptr<T>` over `T*` 
- `const` pointers left-aligned: `Ptr<const Type>`
- No bin-packing (one argument per line when wrapped)
- Always break template declarations

Run before committing:
```bash
clang-format -i src/module/model/file.cc
```

### Logging (NS_LOG Framework)

```cpp
NS_LOG_COMPONENT_DEFINE("MyComponent");

// Usage in code
NS_LOG_DEBUG("Packet arrived with size " << packet->GetSize());
NS_LOG_INFO("Channel busy, backing off");
NS_LOG_WARN("Invalid parameter " << value);
```

Enable at runtime: `NS_LOG=MyComponent=all ./ns3 run adr-example`

## Critical Module Dependencies

**Common dependency graph:**
- `core` → fundamental types, timers, random variables
- `network` → nodes, devices, protocols
- `internet` → TCP/IP stack
- `wifi`, `csma`, `point-to-point` → link layer tech
- `routing` → global/dynamic routing
- `mobility` → node movement
- Domain modules (`lorawan`, `lte`, `wifi`) depend on lower layers

**Circular dependency rule:** Strictly forbidden. If needed, use forward declarations + `Ptr<>` in headers.

## File Organization Rules

- `.h` files go in `model/` or `helper/` (matching `.cc` counterpart)
- `#include "ns3/..."` for public ns-3 headers (not `<>`)
- Local includes last: `#include "lora-net-device.h"`
- Include order: ns-3 core, other modules, local (via clang-format)

## Git & Contribution Workflow

All commits require:
1. **Module prefix:** `core: Add EventId equality` or `lorawan: Fix ADR calculation`
2. **Present tense:** "Add feature" not "Added feature"
3. **Issue reference:** `(fixes #issue)` if closing an issue
4. **72-char first line limit**
5. **Pass test.py** before opening merge request

Example good commit:
```
lorawan: (fixes #1234) Improve ADR algorithm stability

- Add hysteresis to DR change decisions
- Reduce false positives in link quality detection
- Add unit test coverage for edge cases
```

## Common Pitfalls

| Mistake | Fix |
|---------|-----|
| `new Ptr<Type>()` | Use `Create<Type>()` or `CreateObject<Type>()` |
| Including `"base.cc"` | Only include `.h` files; never `.cc` |
| Circular module deps | Use `Ptr<>` + forward declarations in headers |
| Not using helpers | Callbacks/attributes won't connect properly |
| Hardcoded constants | Add `AddAttribute` for tunability |
| `std::shared_ptr<>` | Use `Ptr<>` for ns-3 objects only |
| Callbacks in model ctors | Callbacks set up in helpers, not models |

## Key Files to Reference

- **Style guide:** `.clang-format`, `.clang-tidy`
- **Build system:** Root `CMakeLists.txt`, `src/CMakeLists.txt`
- **Module template:** `src/lorawan/` (well-documented module)
- **Example pattern:** `src/lorawan/examples/adr-example.cc`
- **Test pattern:** `src/core/test/ptr-test-suite.cc`
- **Helper pattern:** `src/lorawan/helper/lora-helper.cc`

## Python Bindings

- Bindings auto-generated in `bindings/python/` via **cppyy**
- Not all C++ APIs exposed (check ns3 module documentation)
- Python examples in `examples/*/` with `*.py` extension
- Test with: `./test.py --pyexample=examples/wireless/mixed-wireless.py`
- Require `ENABLE_PYTHON_BINDINGS=ON` in build config

## Quick Reference: Typical Example Structure

```cpp
#include "ns3/command-line.h"
#include "ns3/core-module.h"      // Simulator, LogComponent
#include "ns3/network-module.h"    // Nodes, NetDevices
#include "ns3/lorawan-module.h"    // Domain-specific
#include "ns3/mobility-module.h"   // Positioning

using namespace ns3;
using namespace lorawan;

NS_LOG_COMPONENT_DEFINE("MyExample");

int main(int argc, char* argv[])
{
    // Parse command line
    CommandLine cmd(__FILE__);
    cmd.Parse(argc, argv);
    
    // Create topology
    Ptr<Node> gateway = CreateObject<Node>();
    
    // Configure with helpers
    LoraHelper helper;
    helper.SetDeviceType(GATEWAY);
    helper.Install(gateway);
    
    // Run simulation
    Simulator::Stop(Seconds(100));
    Simulator::Run();
    Simulator::Destroy();
    
    return 0;
}
```
