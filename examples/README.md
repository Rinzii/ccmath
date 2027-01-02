# Examples

If you're new to CCMath, try the [unit circle example](src/unit_circle.cpp).
It prints the sine and cosine of a few common angles.

With a [supported C++17 compiler](../README.md#compiler-support), you can build and run it from the repository root.

```sh
c++ -std=c++17 -Iinclude -Iexamples/common examples/src/unit_circle.cpp -o unit_circle
./unit_circle
```

## Standalone projects

To try an example outside the repository, [generate a standalone project](../CONTRIBUTING.md#library-build-files) with its own copy of CCMath.
Here's how to build the unit circle example with CMake and Ninja.

```sh
uv run --locked --no-dev ccmath generate --examples unit_circle
cmake -S out/examples/unit_circle -B out/build-unit-circle -G Ninja
cmake --build out/build-unit-circle
out/build-unit-circle/unit_circle
```

We generate CMake files by default. You can also combine options such as `--cmake` and `--msbuild`.
To generate each example for every supported build system, use `--all` with `--examples`.

```sh
uv run --locked --no-dev ccmath generate --all --examples
```

Once you've generated the MSBuild files, open the .vcxproj file in Visual Studio or build it from a Developer Command Prompt.

```bat
msbuild out\examples\unit_circle\unit_circle.vcxproj /p:Configuration=Release /p:Platform=x64
```

## Repository targets

If you're updating an example, please edit the original in [src](src/). You can then build it from the repository root.

```bash
cmake -S . -B out/build-examples -G Ninja -DCCMATH_BUILD_EXAMPLES=ON -DCCMATH_BUILD_TESTS=OFF
cmake --build out/build-examples --target ccmath-example-unit_circle
out/build-examples/examples/ccmath-example-unit_circle
```

To add an example, put a .cpp file in [src](src/). CMake uses the file name without its extension and adds the `ccmath-example-*` prefix.
You can also build all the examples with the ccmath-example-all target.
