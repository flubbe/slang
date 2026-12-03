# Scripting Language

This repository is for learning how to build a scripting language, that is, a compiler
and an interpreter. The current iteration of the language should be fairly feature complete,
though it is certainly rough around the edges.

Some features include:
- Some [JIT support](src/jit) for macOS/AArch64, Linux/x86_64.
- Preliminary [bindings](src/bindings) for C and Rust.

The command line interface (in [src/main.cpp](src/main.cpp) and [src/commandline](src/commandline))
provides these commands:

- `slang compile`: Compiles a source file into bytecode.
- `slang disasm`: Disassemble a module and print the bytecode.
- `slang fmt`: Format individial source files (`*.sl`), or recursively format all source files in a directory.
- `slang run`: Run the main function from a compiled file.
- `slang lsp`: Run the language server (`slang lsp --server`; used by the VS Code extension, not meant to be started manually).

For example:

```bash
$ slang compile src/lang/std.sl -o lang/std.cmod
$ slang compile examples/hello_world.sl
$ slang run examples/hello_world
$ slang fmt examples
$ slang fmt examples/hello_world.sl
```

The last command should result in

```
Hello, World!

Program exited with exit code 0.
```

To get an impression of the generated modules and bytecode, you can use

```bash
$ slang disasm lang/std
$ slang disasm examples/hello_world
```

You can also have a look at the [instruction set](docs/instructions.md).

To see how the language works, have a look at the [examples](examples) and also at
[test/test_compile_ir.cpp](test/test_compile_ir.cpp) and [test/test_output.cpp](test/test_output.cpp).

For an example showing how the interpreter can be integrated into C++, have a look at
[examples/native_integration.cpp](examples/native_integration.cpp), [examples/native_integration.sl](examples/native_integration.sl)
and the necessary setup in [examples/CMakeLists.txt](examples/CMakeLists.txt).

A preliminary (incomplete) documentation of the scripting language can be found [here](docs/language.md).

## Getting started

### Building the project

1. Using _Conan_ and _CMake_ (debug build):
   ```
   $ conan install . --build=missing -s compiler.cppstd=23 -s build_type=Debug
   $ cmake --preset conan-debug
   $ cmake --build --preset conan-debug
   ```
   This project requires a recent C++23 toolchain (for example GCC 14+).
2. Manually:

   The project depends on
   - [`cxxopts`](https://github.com/jarro2783/cxxopts) (==3.2.0)
   - [`GSL`](https://github.com/microsoft/GSL) (==4.1.0)
   - [GoogleTest](https://github.com/google/googletest) (>=1.14.0, <2.0)

   Install/download these, and set up your compiler to point to the corresponding `include` directories.
   Then use `CMake` to build the project.

### Running the tests

Run the tests using `ctest`. Assuming a debug build, run:

```
$ ctest --test-dir build/Debug
```

### The scripting language

A simple _Hello, World_ application looks like

```
import std;

fn main(args: str[]) -> i32
{
    std::println("Hello, World!");
    return 0;
}
```

The language has data type support for `i8`, `i16`, `i32`, `i64`, `f32`, `f64`, `str`, and
custom `struct`'s. Arrays are also supported, though (currently) they have to be one-dimensional.

See [the documentation](docs/language.md) for more details.

### VS Code integration

A language server extension for VS Code can be found in
[`vscode/slang-language-support`](vscode/slang-language-support). Build the `slang`
binary first, then install the extension or open a `.sl` file to auto-launch.

The extension provides syntax highlighting and language server features:
diagnostics, go to definition, find references, document symbols, hover
(with doc comments from module sources), completion, signature help, and
document formatting.

The language server resolves imported modules through search paths. Workspace
folders are used automatically; additional paths can be configured via the
`slang.searchPaths` setting. See [`src/lsp/README.md`](src/lsp/README.md) for
the supported capabilities, configuration, and current limitations.

## Bindings

### C bindings

The C API is provided in [`src/bindings/c`](src/bindings/c).  To compile the bindings you need to enable the corresponding CMake option when configuring the project:

```bash
# Create a build directory (or reuse an existing one)
cmake -B build -DSLANG_BUILD_C_BINDINGS=ON   # enable C bindings
cmake --build build
```

The build produces a shared library `libslang_c` (or `slang_c.dll` on Windows) placed in the build output directory.  Link against it in your own CMake project with:

```cmake
target_link_libraries(your_target PRIVATE slang_c)
```

### Rust bindings

Preliminary Rust bindings are provided in [`src/bindings/rust`](src/bindings/rust). They wrap the C API and provide a more idiomatic Rust interface for working with the interpreter.

Make sure the C bindings are enabled when configuring the project:

```bash
cmake -B build -DSLANG_BUILD_C_BINDINGS=ON
cmake --build build
```

To build and run the Rust binding tests:

```bash
cargo test --manifest-path src/bindings/rust/Cargo.toml
```

An example demonstrating native Rust integration is provided in [`examples/bindings/rust`](examples/bindings/rust).

**Note:** The API is not yet stable, and its ownership and lifetime guarantees have not been fully validated.
