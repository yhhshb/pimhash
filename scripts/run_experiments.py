import sys
import time
import pathlib
import datetime
import subprocess
import inspect

scripts_dir = pathlib.Path(inspect.getframeinfo(inspect.currentframe()).filename).resolve().parent
pimhash_dir = scripts_dir.parent
build_dir = pimhash_dir / "build"
pimhash_exe = build_dir / "pimhash"
subroutine = build_dir / "dpuSubroutine"

print("pimhash dir is: " + str(pimhash_dir))

def run_pimhash(
    tmp_dir: str,
    nthreads: int,
    ndpus: int,
    max_ram: int,
    nkeys: int, 
    load_factor: float, 
    p1: float, 
    p2: float,
    output_folder: str,
    verbosity_level: int
    ):
    command = []
    command += [pimhash_exe, "build"]
    command += ["-e", subroutine]
    command += ["-t", str(nthreads)]
    command += ["-u", str(ndpus)]
    command += ["-m", str(max_ram)]
    command += ["-d", tmp_dir]
    command += ["-n", str(nkeys)]
    command += ["-V", str(verbosity_level)]
    print(command)
    out = subprocess.run(command, capture_output=True, text=True)
    if out.returncode != 0: sys.stderr.write(out.stderr)

    output_folder = pathlib.Path(output_folder)
    stamp = datetime.datetime.fromtimestamp(time.time()).strftime('%Y-%m-%d %H:%M:%S')
    filename = "pimhash_run_{}_lf_{}_p1_{}_p2_{}.txt".format(stamp, load_factor, p1, p2)
    full_output = output_folder / filename
    with open(full_output, "w") as of:
        of.write(out.stdout)

if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("-d", "--tmp-dir", help="temporary directory", type=str, required=True)
    parser.add_argument("-o", "--outdir", help="output directory where to store results", type=str, required=True)
    parser.add_argument("-v", "--verbosity", help="verbosity level", type=int, default=0)
    args = parser.parse_args()

    run_pimhash(args.tmp_dir, 64, 2556, 64000, 12780000, 0.97, 0.45, 0.31, args.outdir, args.verbosity)
    run_pimhash(args.tmp_dir, 64, 2556, 64000, 12780000, 0.98, 0.6, 0.3, args.outdir, args.verbosity)
    run_pimhash(args.tmp_dir, 64, 2556, 64000, 12780000, 0.99, 0.7, 0.2, args.outdir, args.verbosity)