# Shared Win32 component tests

These tests follow their provider's `src/lib-win32/<component>` directories.
They exercise public component contracts; they do not depend on a product
launcher, service, installed package, or another repository at runtime.
The same subtree works under either `test/lib-win32` or `tests/lib-win32`.

The owning project supplies its compiler, architecture, runtime and cache
configuration. Add this directory with CMake `add_subdirectory`, or configure
it as a standalone project. Build `shared-win32-tests`, then run CTest with
`-R "^(shared-|unwind|late_batch|propagate)" --output-on-failure`.

| Provider | Coverage |
| --- | --- |
| handle | Duplication, inheritance, invalid handles and ownership |
| process-image | Machine selection, restricted process access, remote PE bounds/protection and file-handle DLL validation |
| process-launch | Attribute construction/failure cleanup, raw argument tails, suspended creation, exit and launch failure |
| process-hook | Staging, packet validation, unwind, batching, propagation, late-guard races and cross-width payload installation |

After building both architectures, install the pinned supervisor with
`cmake -P tools/headless_run.cmake`, then run the matrix from the repository root.

```text
cmake "-DX86=build/.ninja/x86/shared-tests" "-DX64=build/.ninja/x64/shared-tests" "-DLOG_ROOT=build/matrix" -P tests/lib-win32/verify_matrix.cmake
```

The matrix retains a status record and two output logs per case. It checks all four caller/target
width pairs, invalid payload rejection, process access and low-address
exhaustion using only its own fixture processes. Its deadlines bound tests,
not production behavior. In this repository CMake outputs reside below
`build/.ninja/<configuration>/shared-tests`.

Run `cmake -P tests/lib-win32/process-hook/verify-upstream.cmake` from the checkout
root to compare the process-hook sources with the pinned upstream manifest. Source
identity is independent of these tests: generalized tests are intended for
both consumers and are not asserted to match the upstream test tree until
that project adopts them.
