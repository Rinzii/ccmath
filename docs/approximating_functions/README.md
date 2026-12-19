# Approximating Functions

In [Approximating Functions (PDF)](APPROXIMATING_FUNCTIONS.pdf), I go over how to approximate a function with Sollya, implement it in C++, and check its accuracy.
If you'd like to follow along, take a look at the [C++ examples](cpp/) and [Sollya scripts](sollya/).

Run the commands below from the repository root.

## Building the PDF

To build the guide from the [LaTeX source](APPROXIMATING_FUNCTIONS.tex), you'll need Sollya and a TeX installation with the `acmart` package.
On the first build, the script uses Sollya to generate the data for the figures.

```sh
bash docs/approximating_functions/build.sh
```

If you've changed a Sollya script, rebuild the guide with `--regen-data`.

```sh
bash docs/approximating_functions/build.sh --regen-data
```

## Running the Sollya scripts

You can also run a script on its own. For example, let's check the error in the Taylor approximation of sin.

```sh
guide=docs/approximating_functions
name=sin_taylor_error
mkdir -p "$guide/data" "$guide/logs"
sollya "$guide/sollya/$name.sollya" > "$guide/logs/$name.log" 2>&1
```

You'll find the samples in data/sin_taylor_error.dat under the guide's directory.
Sollya 8.0 can return exit code 3 even when the script succeeds. If you see that code, check logs/sin_taylor_error.log.

To try another [script](sollya/), set name to its file name without the .sollya extension.
