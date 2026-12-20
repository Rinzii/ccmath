from pathlib import Path
import subprocess

here = Path(__file__).resolve().parent
headers = here.parents[2] / "include/ccmath"
kernel = (headers / "math/misc/__lgamma/lgamma_double_impl.hpp").read_text()
gamma = (headers / "__internal/math/misc/gamma_data.hpp").read_text()


def constant(source, name):
    value = source.split(name, 1)[1].split("=", 1)[1].split(";", 1)[0]
    return float.fromhex(value.strip())


if constant(gamma, "k_gamma_base") != 2.875:
    raise ValueError("The gamma reduction interval changed")

center = constant(kernel, "k_log_gamma_center")
table = kernel.split("k_log_gamma_coeffs[]", 1)[1].split("{", 1)[1].split("}", 1)[0]
coefficients = [float.fromhex(value.strip()).hex() for value in table.split(",")]

proof = subprocess.run(
    ["sollya", "--noprompt", "--warnonstderr", here / "lgamma_double.sollya",
     "--args", center.hex(), ",".join(coefficients)],
    check=True, stdout=subprocess.PIPE, text=True,
)
print(proof.stdout, end="")
if "PASS lgamma polynomial" not in proof.stdout:
    raise SystemExit("Could not certify the lgamma polynomial")
