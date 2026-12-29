#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>
#include <time.h>

#define ROW 100
#define COLS 50
#define NUM_THREADS 4
#define FILE_NAME "data.txt"
#define MAX_DIGITS 3 // The largest number written is 100

pthread_mutex_t sum_mutex = PTHREAD_MUTEX_INITIALIZER;
const char *semName = "myfilelockFork3";
sem_t *sem_filelock;
long int sum;
int sumPerThread[NUM_THREADS] = {0};
int lines_read_by_thread[NUM_THREADS];

// FUNCTIONS
void signal_handler(int signo);
void* processLine(void* arg);

int main() {
    printf("Welcome to Project 2.\n");

    // Set signal handlers for SIGINT and SIGTERM
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Remove a semaphore an earlier, interrupted run may have left behind,
    // then create a fresh one that starts at 0: the file is not ready yet
    sem_unlink(semName);
    sem_filelock = sem_open(semName, O_CREAT | O_EXCL, 0600, 0);
    if (sem_filelock == SEM_FAILED) {
        perror("Error initializing semaphore");
        exit(EXIT_FAILURE);
    }

    printf("It's time for fork(), we will have 2 processes.\n");

    // Fork a child process
    pid_t pid = fork();
    if (pid == -1) {
        perror("Error forking");
        sem_close(sem_filelock);
        sem_unlink(semName);
        exit(EXIT_FAILURE);
    }

    if (pid == 0) { /* The child process (Process 2) */
        printf("Hello from child: %d\n", getpid());
        printf("Child (pid=%d) process waits parent process.\n", getpid());

        // Child process code (Process 2)
        sem_wait(sem_filelock); // Wait for the signal from the first process
        printf("Child will read the file now, after the semaphore's release.\n");

        // Initialize thread-related variables
        pthread_t threads[NUM_THREADS];
        int count[NUM_THREADS];

        // Create threads
        for (int i = 0; i < NUM_THREADS; ++i) {
            count[i] = i;
            // Create a thread for each group of lines, passing the thread number as an argument
            if (pthread_create(&threads[i], NULL, processLine, &count[i]) != 0) {
                perror("Error creating thread");
                exit(EXIT_FAILURE);
            }
        }
        printf("Threads are now created\n");

        // Wait for the threads to complete their task
        for (int i = 0; i < NUM_THREADS; ++i) {
            pthread_join(threads[i], NULL);
        }

        printf("Threads joined.\n");

        // Print the results
        printf("Sum Of Each Thread:\n");
        for (int i = 0; i < NUM_THREADS; ++i) {
            printf("Thread %d: Sum = %d, Lines Read = %d\n", i + 1, sumPerThread[i], lines_read_by_thread[i]);
        }
        printf("Total Sum: %ld\n", sum);

    } else { /* The parent process (Process 1) */
        printf("Hello from parent: %d\n", getpid());

        // Open or create the file with read and write permissions only for the owner
        int fd = open(FILE_NAME, O_RDWR | O_CREAT | O_TRUNC, 00600);
        if (fd == -1) {
            perror("Error opening or creating the file");
            kill(pid, SIGKILL);
            sem_close(sem_filelock);
            sem_unlink(semName);
            exit(EXIT_FAILURE);
        }

        // Initialize the random number generator
        srand(time(NULL));

        // The parent adds up what it writes, so the child's total can be checked against it
        long int expected_sum = 0;

        // Write 100 lines with 50 random numbers in each line
        for (int i = 0; i < ROW; ++i) {
            for (int j = 0; j < COLS; ++j) {
                // Generate a random number from 0 to 100
                int num = rand() % 101;
                expected_sum += num;

                // Convert the random number to a string
                char numStr[MAX_DIGITS + 1]; // Up to 3 digits and the closing '\0'
                int numChars = snprintf(numStr, sizeof(numStr), "%d", num);

                // Write the number, then a space unless it's the last number in the line
                if (write(fd, numStr, numChars) == -1 || (j < COLS - 1 && write(fd, " ", 1) == -1)) {
                    perror("Failed to write to the file");
                    close(fd);
                    return 1;
                }
            }

            // Add a newline character at the end of each line
            if (write(fd, "\n", 1) == -1) {
                perror("Failed to write to the file");
                close(fd);
                return 1;
            }
        }

        // Close the file before telling the child it can read it
        close(fd);
        printf("Parent process wrote to (data.txt) file, numbers adding up to %ld\n", expected_sum);

        // Release the semaphore, signaling that writing is complete
        sem_post(sem_filelock);

        // Wait for the child process to finish
        int status;
        waitpid(pid, &status, 0);
        printf("Parent cleaning up\n");

        // Remove the semaphore's name, now that both processes are done with it
        sem_unlink(semName);
    }

    // Close semaphore and destroy mutex
    sem_close(sem_filelock);
    pthread_mutex_destroy(&sum_mutex);

    return 0;
}

void* processLine(void* arg) {
    // Extract thread ID from the argument
    int thread_id = *((int*)arg);

    // Open the file for reading. Each thread gets its own file descriptor,
    // so no lock is needed here
    int fd = open(FILE_NAME, O_RDONLY);

    // Check for file open errors
    if (fd == -1) {
        perror("Error opening file");
        exit(1);
    }

    // Buffer to read characters from the file
    char buffer[35000];
    ssize_t bytesRead;
    char number_str[MAX_DIGITS + 1]; // Up to 3 digits and the closing '\0'
    int end = 0;

    // Array to store numbers from the file
    int array[ROW * COLS]; // Size of the array (100 x 50)
    int index = 0; // Index to store elements in the array

    // Read characters from the file into the buffer
    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
        // Process each character in the buffer
        for (ssize_t i = 0; i < bytesRead; ++i) {
            // If the character is a digit, add it to the number string
            if (isdigit((unsigned char)buffer[i])) {
                if (end < MAX_DIGITS) {
                    number_str[end++] = buffer[i];
                }
            } else if (buffer[i] == ' ' || buffer[i] == '\n') {
                // If a space or newline is encountered, convert the number string to an integer
                if (end > 0 && index < ROW * COLS) {
                    number_str[end] = '\0';
                    // Store the number in the array
                    array[index++] = atoi(number_str);
                }
                end = 0;
            }
        }
    }

    // Close the file
    close(fd);

    if (index < ROW * COLS) {
        fprintf(stderr, "Thread %d found %d numbers in %s, expected %d\n", thread_id + 1, index, FILE_NAME, ROW * COLS);
        exit(1);
    }

    // Calculate the sum for the assigned lines in the array:
    // thread 1 takes lines 0, 4, 8, ..., thread 2 takes lines 1, 5, 9, ... and so on
    int lines = 0;
    for (int i = thread_id; i < ROW; i += NUM_THREADS) {
        int local_sum = 0;
        // Sum the values in the assigned line
        for (int j = 0; j < COLS; ++j) {
            local_sum += array[i * COLS + j];
#ifdef VERBOSE
            printf("Thread %d Add Number: %d\n", thread_id + 1, array[i * COLS + j]);
#endif
        }
        ++lines;

        // Update the global sum for this thread using mutex
#ifdef VERBOSE
        printf("Lock Mutex.\n");
#endif
        pthread_mutex_lock(&sum_mutex);
        sumPerThread[thread_id] += local_sum;
        sum += local_sum;
        pthread_mutex_unlock(&sum_mutex);
#ifdef VERBOSE
        printf("Free Mutex.\n");
#endif
    }

    // Update the number of lines read by this thread
    lines_read_by_thread[thread_id] = lines;

    // Exit the thread
    pthread_exit(NULL);
}

void signal_handler(int signo) {
    // Check if the signal is either SIGINT or SIGTERM
    if (signo == SIGINT || signo == SIGTERM) {
        // Variable to store the user's response
        char response;
        // Print a newline for better formatting
        printf("\n");
        // Prompt the user with a termination confirmation message
        printf("Do you really want to terminate the program? (y/n): \n");
        // Read the user's response from standard input
        scanf(" %c", &response);
        // Check if the user's response is 'y' or 'Y'
        if (response == 'y' || response == 'Y') {
            // Close the semaphore and remove its name, so the next run starts clean
            sem_close(sem_filelock);
            sem_unlink(semName);
            // Exit the program
            exit(0);
        }
    }
}
