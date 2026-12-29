<img src="assets/banner.svg" width="100%" alt="Multi-threaded file processing in C: a parent process writes data.txt and releases a semaphore, then four threads in a child process each sum every fourth line and add their result to a shared total under a mutex">

<p align="center">
  <br>
  <img src="https://img.shields.io/badge/C-POSIX-0a0d1f?style=flat-square&logo=c&logoColor=a8b9cc&labelColor=0a0d1f&color=6366f1" alt="C, POSIX">
  <img src="https://img.shields.io/badge/pthreads-4_threads-0a0d1f?style=flat-square&labelColor=0a0d1f&color=22d3ee" alt="pthreads, 4 threads">
  <img src="https://img.shields.io/badge/runs_on-Linux-0a0d1f?style=flat-square&logo=linux&logoColor=fcc624&labelColor=0a0d1f&color=34d399" alt="Runs on Linux">
</p>

<p align="center">
  <a href="#how-it-works"><b>How it works</b></a>
  &nbsp;&middot;&nbsp;
  <a href="#building-and-running">Building and running</a>
  &nbsp;&middot;&nbsp;
  <a href="#checked-with-sanitizers">Checked with sanitizers</a>
</p>

<br>

A C program that splits one job across two processes and four threads. The parent process writes a file of random numbers; the child waits until the file is ready, then four threads add up the lines between them and combine their results into one total. It's a compact tour of `fork()`, POSIX threads, a named semaphore and a mutex, and of what each one is for.

<br>

## How it works

```mermaid
sequenceDiagram
    participant P as Parent process
    participant S as Semaphore (starts at 0)
    participant C as Child process
    participant T as 4 threads
    P->>C: fork()
    C->>S: sem_wait, blocks until the file is ready
    P->>P: write data.txt, 100 lines × 50 numbers
    P->>S: sem_post
    S-->>C: wakes up
    C->>T: pthread_create × 4
    T->>T: each sums every 4th line
    T->>C: add to the total, one at a time under the mutex
    C->>C: print the sums per thread and the total
    P->>P: waitpid, then remove the semaphore
```

| Piece | What it does here | Why it's needed |
|---|---|---|
| **`fork()`** | Splits the program into a parent, which writes the file, and a child, which reads it | Two processes doing different jobs at the same time |
| **Named semaphore** | Starts at 0. The child's `sem_wait` blocks until the parent's `sem_post` says the file is complete | Without it, the child could read a half-written file. A *named* semaphore can be shared by two separate processes |
| **4 threads** | Thread 1 sums lines 0, 4, 8, …, thread 2 lines 1, 5, 9, …, and so on, 25 lines each | The work is split evenly, and the threads run in parallel |
| **Mutex** | Guards the shared total and the per-thread sums while a thread adds its line | Two threads updating the same number at once could lose one of the updates |

The parent also adds up every number it writes, so you can check that the threads' total matches it.

<br>

## Building and running

You need **gcc** on **Linux** (or WSL). The program uses POSIX threads and named semaphores.

```bash
git clone https://github.com/kotsarakos/multi-threading-file-processing.git
cd multi-threading-file-processing

gcc -Wall -o file_processing file_processing.c -lpthread -lrt
./file_processing
```

A real run looks like this. The numbers are random, so yours will differ, but the parent's total and the threads' total always match:

```
Welcome to Project 2.
It's time for fork(), we will have 2 processes.
Hello from parent: 15103
Hello from child: 15104
Child (pid=15104) process waits parent process.
Parent process wrote to (data.txt) file, numbers adding up to 250495
Child will read the file now, after the semaphore's release.
Threads are now created
Threads joined.
Sum Of Each Thread:
Thread 1: Sum = 62408, Lines Read = 25
Thread 2: Sum = 63608, Lines Read = 25
Thread 3: Sum = 61812, Lines Read = 25
Thread 4: Sum = 62667, Lines Read = 25
Total Sum: 250495
Parent cleaning up
```

To watch every number each thread adds, and each lock and unlock of the mutex, build with `-DVERBOSE`:

```bash
gcc -Wall -DVERBOSE -o file_processing file_processing.c -lpthread -lrt
```

<details>
<summary><b>Changing the numbers</b></summary>
<br>

The sizes are constants at the top of [`file_processing.c`](file_processing.c):

| Constant | Default | Meaning |
|---|---:|---|
| `ROW` | 100 | Lines in `data.txt` |
| `COLS` | 50 | Numbers per line, each from 0 to 100 |
| `NUM_THREADS` | 4 | Threads that share the lines |
| `FILE_NAME` | `data.txt` | The file written and read |

Lines are dealt out in turn, so any number of threads works, even one that doesn't divide `ROW` evenly: each thread reports how many lines it actually read.

</details>

<br>

## Checked with sanitizers

The program was built and run with the compiler's runtime checkers, which catch memory and threading bugs that a normal run can hide:

| Check | Build flag | Result |
|---|---|---|
| Memory errors | `-fsanitize=address` | No errors |
| Undefined behaviour | `-fsanitize=undefined` | No errors |
| Data races between threads | `-fsanitize=thread` | No races |

AddressSanitizer is how an earlier bug was found: the buffer for each number had room for two digits and the closing `\0`, so reading `100` wrote one byte past its end. It now holds three digits, and the parser never writes more.

<details>
<summary><b>Project layout</b></summary>
<br>

```
file_processing.c   the whole program: parent, child, threads and the signal handler
assets/             the banner of this README
```

`data.txt` and the compiled `file_processing` are created when you build and run, and are ignored by git.

</details>

<br>

<p align="center">
  <sub>Made by <a href="https://github.com/kotsarakos"><b>Konstantinos Kotsaras</b></a> · <a href="https://kotsaras.dev">kotsaras.dev</a></sub>
</p>
