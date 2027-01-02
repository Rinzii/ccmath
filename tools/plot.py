#!/usr/bin/env python3
# Copyright (c) Ian Pike
# Copyright (c) CCMath contributors
#
# CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
# See LICENSE for more information.
#
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Plot google-benchmark CSV or JSON output for CCMath benchmarks.

Derived from https://github.com/lakshayg/google_benchmark_plot/ with CCMath-specific tweaks.
TODO: Support averaged or multi-run benchmark exports.
"""
import argparse
import json
import logging
import pathlib
import sys

import matplotlib.pyplot as plt
import pandas as pd

logging.basicConfig(format="[%(levelname)s] %(message)s")

METRICS = [
    "real_time",
    "cpu_time",
    "bytes_per_second",
    "items_per_second",
    "iterations",
]
TRANSFORMS = {"": lambda x: x, "inverse": lambda x: 1.0 / x}


def get_default_ylabel(args):
    """Compute default ylabel for commandline args"""
    label = ""

    if args.transform == "":
        label = args.metric
    else:
        label = args.transform + "(" + args.metric + ")"

    if args.relative_to is not None:
        label += " relative to %s" % args.relative_to

    return label


def parse_args():
    """Parse commandline arguments"""
    parser = argparse.ArgumentParser(description="Visualize google-benchmark output")
    parser.add_argument(
        "-f",
        metavar="FILE",
        type=argparse.FileType("r"),
        default=sys.stdin,
        dest="file",
        help="path to file containing the csv or json benchmark data",
    )
    parser.add_argument(
        "-m",
        metavar="METRIC",
        choices=METRICS,
        default=METRICS[0],
        dest="metric",
        help="metric to plot on the y-axis, valid choices are: %s" % ", ".join(METRICS),
    )
    parser.add_argument(
        "-t",
        metavar="TRANSFORM",
        choices=TRANSFORMS.keys(),
        default="",
        help="transform to apply to the chosen metric, valid choices are: %s"
        % ", ".join(list(TRANSFORMS)),
        dest="transform",
    )
    parser.add_argument(
        "-r",
        metavar="RELATIVE_TO",
        type=str,
        default=None,
        dest="relative_to",
        help="plot metrics relative to this label",
    )
    parser.add_argument(
        "--xlabel", type=str, default="input size", help="label of the x-axis"
    )
    parser.add_argument("--ylabel", type=str, help="label of the y-axis")
    parser.add_argument("--title", type=str, default="", help="title of the plot")
    parser.add_argument("--compiler", help="compiler label overriding the JSON context.compiler string")
    parser.add_argument(
        "--logx", action="store_true", help="plot x-axis on a logarithmic scale"
    )
    parser.add_argument(
        "--logy", action="store_true", help="plot y-axis on a logarithmic scale"
    )
    parser.add_argument(
        "--output", type=str, default="", help="File in which to save the graph"
    )

    args = parser.parse_args()

    if args.ylabel is None:
        args.ylabel = get_default_ylabel(args)

    return args


def parse_input_size(name):
    splits = name.split("/")

    if len(splits) == 1:
        return 1

    return int(splits[1])


def read_data(args):
    """Read and process dataframe using commandline args"""
    extension = pathlib.Path(args.file.name).suffix

    try:
        if extension == ".csv":
            data = pd.read_csv(args.file, usecols=["name", args.metric])
        elif extension == ".json":
            json_data = json.load(args.file)
            data = pd.DataFrame(json_data["benchmarks"])

            context = json_data.get("context")

            if isinstance(context, dict) and isinstance(context.get("compiler"), str):
                data.attrs["compiler"] = context["compiler"]
        else:
            logging.error("Unsupported file extension '{}'".format(extension))
            exit(1)
    except ValueError:
        logging.error(
            'Could not parse the benchmark data. Did you forget "--benchmark_format=[csv|json] when running the benchmark"?'
        )
        exit(1)

    data["label"] = data["name"].apply(lambda x: x.split("/")[0])
    data["input"] = data["name"].apply(parse_input_size)
    data[args.metric] = data[args.metric].apply(TRANSFORMS[args.transform])

    return data


def metric_direction(metric, transform):
    if metric == "iterations":
        return "Calibration count"

    lower_is_better = metric in ("real_time", "cpu_time")

    if transform == "inverse":
        lower_is_better = not lower_is_better

    return "Lower is better" if lower_is_better else "Higher is better"


def plot_groups(label_groups, args, compiler):
    """Display the processed data"""

    for label, group in label_groups.items():
        plt.plot(group["input"], group[args.metric], label=label, marker=".")

    if args.logx:
        plt.xscale("log")

    if args.logy:
        plt.yscale("log")

    plt.xlabel(args.xlabel)
    plt.ylabel(f"{args.ylabel}\n{metric_direction(args.metric, args.transform)}")

    compiler_label = f"Compiler: {compiler.strip() or 'unrecorded'}"
    plt.title(f"{args.title}\n{compiler_label}" if args.title else compiler_label)
    plt.legend()

    if args.output:
        logging.info("Saving to %s" % args.output)
        plt.savefig(args.output)
    else:
        plt.show()


def main():
    """Entry point of the program"""
    args = parse_args()
    data = read_data(args)
    label_groups = {}

    for label, group in data.groupby("label"):
        label_groups[label] = group.set_index("input", drop=False)

    if args.relative_to is not None:
        try:
            baseline = label_groups[args.relative_to][args.metric].copy()
        except KeyError as key:
            msg = "Key %s is not present in the benchmark output"
            logging.error(msg, str(key))
            exit(1)

    if args.relative_to is not None:
        for label in label_groups:
            label_groups[label][args.metric] /= baseline

    compiler = args.compiler if args.compiler is not None else data.attrs.get("compiler", "")
    plot_groups(label_groups, args, compiler)


if __name__ == "__main__":
    main()
