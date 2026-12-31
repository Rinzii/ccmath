from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[2] / "tools" / "proofs" / "math"))
from cpp_source import initializer, numbers, parse, scalar
from proof_sources import sources

kernel = parse(sources.header("lgamma_double_impl.hpp"))
gamma = parse(sources.header("gamma_data.hpp"))

if float.fromhex(scalar(gamma, "k_gamma_base")) != 2.875:
    raise ValueError("The gamma reduction interval changed")

center = float.fromhex(scalar(kernel, "k_log_gamma_center"))
table = initializer(kernel, "k_log_gamma_coeffs", array=True, element="double")
coefficients = [float.fromhex(value).hex() for value in numbers(table)]

proof = subprocess.run(
    ["sollya", "--noprompt", "--warnonstderr", here / "lgamma_double.sollya",
     "--args", center.hex(), ",".join(coefficients)],
    check=True, stdout=subprocess.PIPE, text=True,
)
print(proof.stdout, end="")

if "PASS lgamma polynomial" not in proof.stdout:
    raise SystemExit("Could not certify the lgamma polynomial")
