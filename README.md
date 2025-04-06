# Multi-threading File Processing 🧵📄

This program processes a data file using multiple **processes** and **threads** to calculate the sum of numbers in each line of the file. It demonstrates the use of **semaphores** and **mutex** for synchronization and protection of shared resources. 

## Features ✨
- 🧑‍💻 **Multi-threading**: Uses threads to process lines concurrently.
- 🔒 **Mutex**: Protects the global sum from race conditions.
- 📂 **File handling**: Reads and writes to a data file with numbers.
- ⚙️ **Semaphore**: Synchronizes processes for proper file access.
  
## How It Works 🛠️
1. **Parent Process**: Generates a file `data.txt` with random numbers and writes it to disk. 
2. **Child Process**: Reads the file and calculates the sum for each thread. 
3. **Threads**: Each thread processes specific lines of the file and calculates a local sum. 
4. **Synchronization**: Semaphores are used to ensure proper coordination between processes. Mutex ensures that the sum is correctly updated by the threads.

## Installation 🔽

Clone this repository and compile the code using the following commands:

```bash
git clone <repository-url>
cd <repository-directory>
gcc -o file_processing file_processing.c -lpthread -lrt
```
## Usage 🚀
After compiling, run the program:

```bash
./file_processing
```
The program will:

Write 100 lines of random numbers to data.txt (in the parent process).

Read the file, process the numbers, and calculate the sum in parallel (in the child process).

## License 📜
This project is licensed under the MIT License - see the LICENSE file for details.

## Author
Konstantinos Kotsaras

