# Examples

Build and run the unit circle example from the repository root.

```bash
cmake -S . -B out/examples -G Ninja -DCCMATH_BUILD_EXAMPLES=ON -DCCMATH_BUILD_TESTS=OFF
cmake --build out/examples --target ccmath-example-unit_circle
out/examples/examples/ccmath-example-unit_circle
```

To add an example, put its source in [src](src/) and add its filename stem to the appropriate family in the [example registry](../cmake/config/ExampleModuleRegistry.cmake). Reconfigure to build the new target.
