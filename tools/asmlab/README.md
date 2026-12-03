# Assembly analysis

asmlab disassembles registered CCMath functions and scores the instructions with llvm-mca. Run these commands from the repository root to set up the tools, list targets, and inspect a kernel.

```bash
bash tools/asmlab/scripts/bootstrap.sh
python3 tools/asmlab/scripts/asmlab.py list
python3 tools/asmlab/scripts/asmlab.py check powf_impl --arch x86-64-v3 --source-map
```

Reports go to out/asmlab/reports/. Check that the disassembly contains the kernel body. A libm call or a lone jump can hide the instructions you want to measure. Constant-expression probes check compile-time behavior separately. Static scores estimate runtime performance. Control-flow recovery can miss indirect branches and register pressure is a heuristic. Compare against hardware benchmarks and run the accuracy gate before merging.

Use the [command-line tool](scripts/asmlab.py) with --help for baselines, diffs, scenarios, and variants. Refresh a variant if its base file changes. The [registry](registry/) defines targets, input profiles, and accuracy gates. The default [rigorous gate](rigorous_gate.sh) uses Docker. CCMATH_RIGOROUS_GATE selects an alternative script.
