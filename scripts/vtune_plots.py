import os
import sys
import numpy as np
import pandas as pd
import seaborn as sns
import matplotlib.pyplot as plt

def vtune_plot_main(args):
    level1_metrics_names = [
        "Retiring", 
        "Front-End Bound", 
        "Bad Speculation",
        "Back-End Bound",
    ]
    level2_metrics_names = [
        "Light Operations", 
        "Heavy Operations", 
        "Front-End Latency", 
        "Front-End Bandwidth", 
        "Branch Mispredict", 
        "Machine Clears", 
        "Memory Bound", 
        "Core Bound"
    ]
    all_metrics_names = level1_metrics_names + level2_metrics_names

    df = pd.DataFrame(pd.read_csv(args.input), index=None)
    all_metrics = df[df["Metric Name"].isin(all_metrics_names)]
    del(df)
    all_metrics["Metric Value"] = pd.to_numeric(all_metrics["Metric Value"])
    all_metrics["Hierarchy Level"] = all_metrics["Hierarchy Level"].astype(str)

    level1_metrics = all_metrics[all_metrics["Metric Name"].isin(level1_metrics_names)].copy()
    level1_sum = level1_metrics["Metric Value"].sum()
    print(level1_sum)

    level2_metrics = all_metrics[all_metrics["Metric Name"].isin(level2_metrics_names)].copy()
    level2_sum = level2_metrics["Metric Value"].sum()
    print(level2_sum)

    level2_metrics["Metric Value"] = level2_metrics["Metric Value"].multiply(level1_sum / level2_sum)
    updated_sum = level2_metrics["Metric Value"].sum()
    print(updated_sum)

    all_metrics = pd.concat([level1_metrics, level2_metrics], ignore_index=True, sort=False)
    
    fig, ax = plt.subplots()
    sns.histplot(all_metrics, 
                 y="Hierarchy Level", 
                 hue="Metric Name", 
                 weights="Metric Value", 
                 multiple="stack", 
                 discrete=True, 
                 shrink=0.99, 
                 kde_kws=dict(linewidth=1),
                 ax=ax
    )
    ax.invert_xaxis()
    sns.move_legend(ax, "lower center", bbox_to_anchor=(.5, 1), ncol=len(all_metrics_names), title=None, frameon=False)
    ax.set_xlabel("% of pipeline slots")
    if (args.output): fig.savefig(args.output + ".pdf", bbox_inches="tight")
    else: plt.show()

def summary_template_main(args):
    print("/opt/intel/oneapi/vtune/latest/bin64/vtune -format csv -csv-delimiter comma -result-dir <dir> -report-output <summary_output.csv> -report summary")

def hotspots_template_main(args):
    print("/opt/intel/oneapi/vtune/latest/bin64/vtune -format csv -csv-delimiter comma -result-dir <dir> -report-output <hotspots_output.csv> -report hotspots")

def main(args):
    if (args.command == "summary"): return vtune_plot_main(args)
    elif (args.command == "summary-template"): return summary_template_main(args)
    elif (args.command == "hotspots-template"): return hotspots_template_main(args)
    else: sys.stderr.write("-h to list available subcommands\n")

def parser_init():
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("__default")
    subparsers = parser.add_subparsers(dest="command")

    parser_vtune_summary = subparsers.add_parser("summary", help="Plot VTune summary csv")
    parser_vtune_summary.add_argument("-i", "--input", help="csv file containing VTune summary", type=str, required=True)
    parser_vtune_summary.add_argument("-o", "--output", help="output file name (PDF format, extension added automatically)", type=str, required=False)

    parser_vtune_summary = subparsers.add_parser("hotspots", help="Plot VTune hotspots csv")
    parser_vtune_summary.add_argument("-i", "--input", help="csv file containing VTune hotspots", type=str, required=True)

    parser_get_vtune_summary_command_template = subparsers.add_parser("summary-template", help="Get template for generating summary csv from VTune report")
    parser_get_vtune_hotspots_command_template = subparsers.add_parser("hotspots-template", help="Get template for generating hotspots csv from VTune report")

    return parser

if __name__ == "__main__":
    parser = parser_init()
    args = parser.parse_args(sys.argv)
    main(args)