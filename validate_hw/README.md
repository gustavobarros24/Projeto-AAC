# Validate Hardware

## Setup

### HPL

First start by fetching the HPL benchmark (if not already present in this repository):

```sh
wget https://www.netlib.org/benchmark/hpl/hpl-2.3.tar.gz
tar xvf hpl-2.3.tar.gz
```

Next ensure the necessary symlinks for each partition to the appropriate
Makefile are in place:

```sh
cd hpl-2.3
ln -s ../hpl-files/Make.arm .
ln -s ../hpl-files/Make.x86 .
ln -s ../hpl-files/Make.gpu .
```

This allows for different partitions to be built independently.

Also ensure these 3 .dat files are present in the `hpl-files` directory, as
they will later be copied by the `validate_hw.sh` script to the respective HPL
directory created when building on each partition:
- `HPL-arm.dat`
- `HPL-x86.dat`
- `HPL-gpu.dat`

The modules necessary for building HPL on each partition are as follows:

```sh
module load GCC/13.3.0
module load OpenMPI/5.0.3-GCC-13.3.0
module load OpenBLAS/0.3.27-GCC-13.3.0
```

The `validate_hw.sh` will ~compile~ and run HPL on each partition with respective
dat file based on the PARTITION environment variable defined by each of 3 slurm
(sbatch) jobs (`validate_hw_arm.sh`, `validate_hw_x86.sh`, `validate_hw_gpu.sh`).

Instead of building HPL from source each time, pre-built binaries for each
partition can also be placed in the `hpl-2.3/bin/` directory.

To compile and run using a tty session on each partition, use the following commands:

```sh
# For ARM partition
srun -A f202500010hpcvlabuminhoa -p normal-arm -N 1 -n 48 --time=00:20:00 --pty bash

# Inside ARM tty session
cd hpl-2.3
module load GCC/13.3.0
module load OpenMPI/5.0.3-GCC-13.3.0
module load OpenBLAS/0.3.27-GCC-13.3.0
make arch=arm
cd bin/arm
# Modify HPL.dat if necessary
mpirun -np 48 ./xhpl
```

```sh
# For x86 partition
srun -A f202500010hpcvlabuminhoa -p normal-x86 -N 1 -n 128 --time=00:20:00 --pty bash

# Inside x86 tty session
cd hpl-2.3
module load GCC/13.3.0
module load OpenMPI/5.0.3-GCC-13.3.0
module load OpenBLAS/0.3.27-GCC-13.3.0
make arch=x86
cd bin/x86
# Modify HPL.dat if necessary
mpirun -np 128 ./xhpl
```

### STREAM

For x86 and GPU partitions the STREAM module is available to load directly:

```sh
module load STREAM/5.10-GCC-13.3.0
```

For ARM partition, download STREAM source code with:

```sh
wget wget https://www.cs.virginia.edu/stream/FTP/Code/stream.c
```

And check the `Makefile` on how to compile it with the appropriate compiler and flags.

## Example Usage

To validate hardware on each partition, submit the respective sbatch job:

```sh
sbatch validate_hw_arm.sh
sbatch validate_hw_x86.sh
sbatch validate_hw_gpu.sh
```
