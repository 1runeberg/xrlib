# xrlib tests

The [Catch2](https://github.com/catchorg/Catch2) tests run on the build host without a headset or an active OpenXR runtime.

## Build and run

See the [xrlib build prerequisites](../README.md#prerequisites). From the repo root, run

```sh
git submodule update --init third_party/catch2
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

When you build xrlib on its own, all applicable tests are on by default. Set `XRLIB_BUILD_TESTS=OFF` to skip them.

If you include xrlib with `add_subdirectory()`, set `XRLIB_BUILD_TESTS=ON` to build the tests. Cross builds skip them.

| Target | CMake option | Coverage |
| --- | --- | --- |
| `xrlib-tests` | `XRLIB_TEST_CORE` | Core xrlib |
| `xrlib-profile-tests` | `XRLIB_TEST_CORE` | Controller bindings without the OpenXR loader |
| `xrlib-ext-tests` | `XRLIB_TEST_EXTENSIONS` | Included OpenXR extensions |
| `xrvk-tests` | `XRLIB_TEST_XRVK` | xrvk (requires `ENABLE_XRVK`) |

Excluding an extension also skips tests for extensions that depend on it. CMake hides the test option and omits the target if no tests apply.

The controller and extension tests use [mock OpenXR calls](mocks/openxr.hpp). To run just the extension tests, use

```sh
cmake --build build --config Release --target xrlib-ext-tests
ctest --test-dir build -C Release -L extensions --output-on-failure
```

To build and run just the xrvk tests in a build with xrvk enabled, use

```sh
cmake --build build --config Release --target xrvk-tests
ctest --test-dir build -C Release -L xrvk --output-on-failure
```
