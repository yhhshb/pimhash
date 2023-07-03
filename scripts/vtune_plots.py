import os
import sys
import pathlib
import numpy as np
import pandas as pd
import seaborn as sns
import colorcet as cc
import matplotlib.pyplot as plt

all_hotspot_metrics = [
    "Function",
    "CPU Time",
    "Clockticks",
    "Instructions Retired",
    "CPI Rate",
    "Retiring(%)",
    "Retiring:Light Operations(%)",
    "Retiring:Light Operations:FP Arithmetic(%)",
    "Retiring:Light Operations:FP Arithmetic:FP x87(%)",
    "Retiring:Light Operations:FP Arithmetic:FP Scalar(%)",
    "Retiring:Light Operations:FP Arithmetic:FP Vector(%)",
    "Retiring:Light Operations:FP Arithmetic:FP Vector:128-bit FP Vector(%)",
    "Retiring:Light Operations:FP Arithmetic:FP Vector:256-bit FP Vector(%)",
    "Retiring:Light Operations:Memory Operations(%)",
    "Retiring:Light Operations:Fused Instructions(%)",
    "Retiring:Light Operations:Non Fused Branches(%)",
    "Retiring:Light Operations:Nop Instructions(%)",
    "Retiring:Light Operations:Other(%)",
    "Retiring:Heavy Operations(%)",
    "Retiring:Heavy Operations:Few Uops Instructions(%)",
    "Retiring:Heavy Operations:Microcode Sequencer(%)",
    "Retiring:Heavy Operations:Microcode Sequencer:Assists(%)",
    "Retiring:Heavy Operations:Microcode Sequencer:CISC(%)",
    "Front-End Bound(%)",
    "Front-End Bound:Front-End Latency(%)",
    "Front-End Bound:Front-End Latency:ICache Misses(%)",
    "Front-End Bound:Front-End Latency:ITLB Overhead(%)",
    "Front-End Bound:Front-End Latency:Branch Resteers(%)",
    "Front-End Bound:Front-End Latency:Branch Resteers:Mispredicts Resteers(%)",
    "Front-End Bound:Front-End Latency:Branch Resteers:Clears Resteers(%)",
    "Front-End Bound:Front-End Latency:Branch Resteers:Unknown Branches(%)",
    "Front-End Bound:Front-End Latency:DSB Switches(%)",
    "Front-End Bound:Front-End Latency:Length Changing Prefixes(%)",
    "Front-End Bound:Front-End Latency:MS Switches(%)",
    "Front-End Bound:Front-End Bandwidth(%)",
    "Front-End Bound:Front-End Bandwidth:Front-End Bandwidth MITE(%)",
    "Front-End Bound:Front-End Bandwidth:Front-End Bandwidth MITE:Decoder-0 Alone(%)",
    "Front-End Bound:Front-End Bandwidth:Front-End Bandwidth DSB(%)",
    "Front-End Bound:Front-End Bandwidth:Front-End Bandwidth LSD(%)",
    "Front-End Bound:Front-End Bandwidth:(Info) DSB Coverage(%)",
    "Front-End Bound:Front-End Bandwidth:(Info) LSD Coverage(%)",
    "Front-End Bound:Front-End Bandwidth:(Info) DSB Misses(%)",
    "Bad Speculation(%)",
    "Bad Speculation:Branch Mispredict(%)",
    "Bad Speculation:Machine Clears(%)",
    "Back-End Bound(%)",
    "Back-End Bound:Memory Bound(%)",
    "Back-End Bound:Memory Bound:L1 Bound(%)",
    "Back-End Bound:Memory Bound:L1 Bound:DTLB Overhead(%)",
    "Back-End Bound:Memory Bound:L1 Bound:DTLB Overhead:Load STLB Hit(%)",
    "Back-End Bound:Memory Bound:L1 Bound:DTLB Overhead:Load STLB Miss(%)",
    "Back-End Bound:Memory Bound:L1 Bound:Loads Blocked by Store Forwarding(%)",
    "Back-End Bound:Memory Bound:L1 Bound:Lock Latency(%)",
    "Back-End Bound:Memory Bound:L1 Bound:Split Loads(%)",
    "Back-End Bound:Memory Bound:L1 Bound:4K Aliasing(%)",
    "Back-End Bound:Memory Bound:L1 Bound:FB Full(%)",
    "Back-End Bound:Memory Bound:L2 Bound(%)",
    "Back-End Bound:Memory Bound:L3 Bound(%)",
    "Back-End Bound:Memory Bound:L3 Bound:Contested Accesses(%)",
    "Back-End Bound:Memory Bound:L3 Bound:Data Sharing(%)",
    "Back-End Bound:Memory Bound:L3 Bound:L3 Latency(%)",
    "Back-End Bound:Memory Bound:L3 Bound:SQ Full(%)",
    "Back-End Bound:Memory Bound:DRAM Bound(%)",
    "Back-End Bound:Memory Bound:DRAM Bound:Memory Bandwidth(%)",
    "Back-End Bound:Memory Bound:DRAM Bound:Memory Latency(%)",
    "Back-End Bound:Memory Bound:Store Bound(%)",
    "Back-End Bound:Memory Bound:Store Bound:Store Latency(%)",
    "Back-End Bound:Memory Bound:Store Bound:False Sharing(%)",
    "Back-End Bound:Memory Bound:Store Bound:Split Stores(%)",
    "Back-End Bound:Memory Bound:Store Bound:DTLB Store Overhead(%)",
    "Back-End Bound:Memory Bound:Store Bound:DTLB Store Overhead:Store STLB Hit(%)",
    "Back-End Bound:Memory Bound:Store Bound:DTLB Store Overhead:Store STLB Miss(%)",
    "Back-End Bound:Core Bound(%)",
    "Back-End Bound:Core Bound:Divider(%)",
    "Back-End Bound:Core Bound:Port Utilization(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 0 Ports Utilized(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 0 Ports Utilized:Serializing Operations(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 0 Ports Utilized:Serializing Operations:Slow Pause(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 0 Ports Utilized:Mixing Vectors(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 1 Port Utilized(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 2 Ports Utilized(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:ALU Operation Utilization(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:ALU Operation Utilization:Port 0(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:ALU Operation Utilization:Port 1(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:ALU Operation Utilization:Port 5(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:ALU Operation Utilization:Port 6(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:Load Operation Utilization(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:Load Operation Utilization:Port 2(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:Load Operation Utilization:Port 3(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:Store Operation Utilization(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:Store Operation Utilization:Port 4(%)",
    "Back-End Bound:Core Bound:Port Utilization:Cycles of 3+ Ports Utilized:Store Operation Utilization:Port 7(%)",
    "Back-End Bound:Core Bound:Port Utilization:Vector Capacity Usage (FPU)(%)",
    "Average CPU Frequency",
    "Module,Function (Full)",
    "Source File",
    "Start Address"
]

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
    
    palette = sns.color_palette(cc.glasbey, n_colors=len(all_metrics_names))
    fig, ax = plt.subplots()
    sns.histplot(all_metrics, 
                 y="Hierarchy Level", 
                 hue="Metric Name", 
                 weights="Metric Value", 
                 multiple="stack", 
                 discrete=True, 
                 shrink=0.99, 
                 kde_kws=dict(linewidth=0.5),
                 palette=palette, # sns.color_palette(),
                 ax=ax
    )
    ax.margins(x=0,y=0)
    ax.invert_xaxis()
    ax.set(xticklabels=[])
    # ax.tick_params(bottom=False)
    ax.set_xticks([100, 50, 0], labels=["0", "50", "100"])
    # sns.move_legend(ax, "lower center", bbox_to_anchor=(.5, 1), ncol=len(all_metrics_names), title=None, frameon=False)
    sns.move_legend(ax, "center left", bbox_to_anchor=(1, 0.5), ncol=1, title=None, frameon=False)
    ax.set_xlabel("% of pipeline slots")
    plt.gcf().set_size_inches(args.aspect_ratio_x, args.aspect_ratio_y)
    if (args.output): fig.savefig(args.output + ".pdf", bbox_inches="tight")
    else: plt.show()

def hotspots_postprocessing(input_csv_filename, function_rename: dict):
    columns_to_keep = [
        "Function",
        "Retiring(%)",
        "Front-End Bound(%)",
        "Back-End Bound(%)",
        "Bad Speculation(%)"
    ]
    xname = columns_to_keep[0]
    gname = "Metric"
    yname = "% of pipeline slots"

    df = pd.DataFrame(pd.read_csv(input_csv_filename), index=None)
    df = df.sort_values(["Clockticks"], ascending=False)
    df = df[df[xname].isin(function_rename.keys())]
    df = df[columns_to_keep]# keep relevant columns
    df[xname] = df[xname].replace(function_rename) # rename functions (using dict)
    df = df.melt(xname, var_name=gname, value_name=yname)
    df = df.sort_values([xname])
    fig, ax = plt.subplots()
    sns.barplot(data=df, x=xname, y=yname, hue=gname, ax=ax) # plot grouped histogram showing each function's decomposition
    sns.move_legend(ax, "center left", bbox_to_anchor=(1, 0.5), ncol=1, title=None, frameon=False)
    return fig, ax

def hotspots_plot_main(args):
    results_dir = args.repo_path.joinpath("benchmarks/202307xx_delivrable/results") # hard-coded since hotspots need extra post-processing for renaming functions and filtering
    assert(results_dir.exists())

    std_hotspots_file = results_dir.joinpath("std_hash_table_hotspots.csv")
    std_dict = {
        "std::unordered_map<unsigned long, unsigned char, std::hash<unsigned long>, std::equal_to<unsigned long>, std::allocator<std::pair<unsigned long const, unsigned char>>>::emplace<unsigned long&, unsigned char>" : "insert",
        "std::unordered_map<unsigned long, unsigned char, std::hash<unsigned long>, std::equal_to<unsigned long>, std::allocator<std::pair<unsigned long const, unsigned char>>>::at" : "query",
        "std::unordered_map<unsigned long, unsigned char, std::hash<unsigned long>, std::equal_to<unsigned long>, std::allocator<std::pair<unsigned long const, unsigned char>>>::extract" : "remove"
    }

    kh_hotspots_file = results_dir.joinpath("khash_hash_table_hotspots.csv")
    kh_dict = {
        "kh_put_64" : "insert",
        "query_table" : "query",
        "kh_del_64" : "remove"
    }

    pthash_hotspots_file = results_dir.joinpath("pthash_default_hotspots.csv")
    pthash_dict = {
        "pthash::search_sequential<pthash::internal_memory_builder_single_phf<pthash::murmurhash2_64>::buckets_iterator_t, pthash::internal_memory_builder_single_phf<pthash::murmurhash2_64>::pilots_wrapper_t>" : "build",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::dictionary, (bool)1>::position" : "d 64",
        "pthash::single_phf<pthash::murmurhash2_64, pthash::compact, (bool)1>::position" : "query", #"c 64",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::elias_fano, (bool)1>::position" : "ef 64",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::sdc, (bool)1>::position" : "sdc 64",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::partitioned_compact, (bool)1>::position" : "pc 64",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::dual<pthash::compact, pthash::compact>, (bool)1>::position" : "cc 64",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::dual<pthash::dictionary, pthash::dictionary>, (bool)1>::position" : "dd 64",
        # "pthash::single_phf<pthash::murmurhash2_64, pthash::dual<pthash::dictionary, pthash::elias_fano>, (bool)1>::position" : "d ef 64"
        
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::dictionary, (bool)1>::position" : "d 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::compact, (bool)1>::position" : "c 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::elias_fano, (bool)1>::position" : "ef 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::sdc, (bool)1>::position" : "sdc 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::partitioned_compact, (bool)1>::position" : "pc 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::dual<pthash::compact, pthash::compact>, (bool)1>::position" : "cc 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::dual<pthash::dictionary, pthash::dictionary>, (bool)1>::position" : "dd 128",
        # "pthash::single_phf<pthash::murmurhash2_128, pthash::dual<pthash::dictionary, pthash::elias_fano>, (bool)1>::position" : "d ef 128",
    }
    
    sichash_hotspots_file = results_dir.joinpath("sichash_default_q100M_hotspots.csv")
    sichash_dict = {
        "sichash::SicHash<(bool)0, (unsigned long)64, (int)3>::SicHash<iterators::counting_iterator<unsigned long>>" : "build",
        "SimpleRibbon<(unsigned long)1, (unsigned long)64, unsigned char>::retrieve" : "query"
    }

    experiments = [
        (std_hotspots_file, std_dict),
        (kh_hotspots_file, kh_dict),
        (pthash_hotspots_file, pthash_dict),
        (sichash_hotspots_file, sichash_dict)
    ]

    for f, d in experiments:
        fig, ax = hotspots_postprocessing(f, d)
        plt.gcf().set_size_inches(args.aspect_ratio_x, args.aspect_ratio_y)
        outdir = pathlib.Path(args.output_directory)
        assert(outdir.exists)
        basename = pathlib.Path(f).stem
        # print(basename)
        savepath = outdir.joinpath(basename).with_suffix(".pdf")
        # print(savepath)
        fig.savefig(savepath, bbox_inches="tight")
        # plt.show()

def summary_template_main(args):
    print("/opt/intel/oneapi/vtune/latest/bin64/vtune -format csv -csv-delimiter comma -result-dir <dir> -report-output <summary_output.csv> -report summary")

def hotspots_template_main(args):
    print("/opt/intel/oneapi/vtune/latest/bin64/vtune -format csv -csv-delimiter comma -result-dir <dir> -report-output <hotspots_output.csv> -report hotspots")

def main(args):
    if (args.command == "summary"): return vtune_plot_main(args)
    elif (args.command == "hotspots"): return hotspots_plot_main(args)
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
    parser_vtune_summary.add_argument("-x", "--aspect-ratio-x", help="X dimension for the final figure", type=int, default=16)
    parser_vtune_summary.add_argument("-y", "--aspect-ratio-y", help="Y dimension for the final figure", type=int, default=3)

    parser_vtune_summary = subparsers.add_parser("hotspots", help="Plot VTune hotspots csv")
    parser_vtune_summary.add_argument("-o", "--output-directory", help="output directory of the plots", type=str, required=True)
    parser_vtune_summary.add_argument("-x", "--aspect-ratio-x", help="X dimension for the final figure", type=int, default=16)
    parser_vtune_summary.add_argument("-y", "--aspect-ratio-y", help="Y dimension for the final figure", type=int, default=9)

    parser_get_vtune_summary_command_template = subparsers.add_parser("summary-template", help="Get template for generating summary csv from VTune report")
    parser_get_vtune_hotspots_command_template = subparsers.add_parser("hotspots-template", help="Get template for generating hotspots csv from VTune report")

    return parser

if __name__ == "__main__":
    this = pathlib.Path(sys.argv[0])
    assert this.exists()
    this_path = this.parent.absolute()
    assert this_path.name == "scripts"
    repo_path = this_path.parent
    parser = parser_init()
    args = parser.parse_args(sys.argv)
    setattr(args, "repo_path", repo_path)
    main(args)