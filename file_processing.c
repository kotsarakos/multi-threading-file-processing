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

#define ROW 100
#define COLS 50
#define NUM_THREADS 4
#define FILE_NAME "data.txt"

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

    // Initialize semaphore for file locking
    sem_filelock = sem_open(semName, O_CREAT, 0600, 1);
    if (sem_filelock == SEM_FAILED) {
        perror("Error initializing semaphore");
        exit(EXIT_FAILURE);
    }

    // Initialize mutex for sum protection
    pthread_mutex_init(&sum_mutex, NULL);

    printf("It's time for fork(), we will have 2 processes.\n");

    // Fork a child process
    pid_t pid = fork();
    if (pid == -1) {
        perror("Error forking");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) { /* The child process (Process 2) */
        printf("Hello from child: %d\n", pid);
        printf("Child (pid=%d) process waits parent process.\n", pid);
        sleep(3);

        // Parent process code (Process 2)
        sem_wait(sem_filelock); // Wait for the signal from the first process
        printf("Child will read the file now, after the semaphore's release.\n");

        // Initialize thread-related variables
        pthread_t threads[NUM_THREADS];
        int count[NUM_THREADS];

        // Create threads
        for (int i = 0; i < NUM_THREADS; ++i) {
            count[i] = i;
            // Create a thread for each line of the file, passing the line number as an argument
            pthread_create(&threads[i], NULL, processLine, &count[i]);
        }
        printf("Threads are now created\n");

        // Wait for the threads to complete their task
        for (int i = 0; i < NUM_THREADS; ++i) {
            pthread_join(threads[i], NULL);
        }

        printf("Threads joined.\n");

        sleep(3);

        // Clean up resources (mutex, semaphore) before terminating the process
        pthread_mutex_destroy(&sum_mutex);
        sem_destroy(sem_filelock);

        // Print the results
        printf("Sum Of Each Thread:\n");
        for (int i = 0; i < NUM_THREADS; ++i) {
            printf("Thread %d: Sum = %d, Lines Read = %d\n", i + 1, sumPerThread[i], lines_read_by_thread[i]);
        }
        printf("Total Sum: %ld\n", sum);

    } else { /* The parent process (Process 1) */
        printf("Hello from parent: %d\n", pid);

        // Open or create the file with read and write permissions only for the owner
        int fd = open(FILE_NAME, O_RDWR | O_CREAT | O_TRUNC, 00600);
        if (fd == -1) {
            perror("Error opening or creating the file");
            pthread_mutex_destroy(&sum_mutex);
            sem_destroy(sem_filelock);
            exit(EXIT_FAILURE);
        }

        // Initialize the random number generator
        srand(time(NULL));

        // Write 100 lines with 50 random numbers in each line
        for (int i = 0; i < ROW; ++i) {
            for (int j = 0; j < COLS; ++j) {
                // Generate a random number from 0 to 100
                int num = rand() % 101;

                // Convert the random number to a string
                char numStr[4]; // Assuming a maximum of 3 digits for a number
                int numChars = snprintf(numStr, sizeof(numStr), "%d", num);

                // Write the number to the file
                write(fd, numStr, numChars);

                // Add a space if it's not the last number in the line
                if (j < COLS - 1) {
                    if (write(fd, " ", 1) == -1) {
                        perror("Failed to write to the file");
                        close(fd);
                        return 1;
                    }
                }
            }

            // Add a newline character at the end of each line
            if (write(fd, "\n", 1) == -1) {
                perror("Failed to write to the file");
                close(fd);
                return 1;
            }
        }

        printf("Parent process wrote to (data.txt) file \n");

        // Release the semaphore, signaling that writing is complete
        sem_post(sem_filelock);

        // Wait for the child process to finish
        int status;
        waitpid(pid, &status, 0);
        printf("Parent cleaning up\n");

        // Close the file descriptor and clean up semaphores
        close(fd);
        sem_close(sem_filelock);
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

    // Lock the mutex to protect critical sections
    pthread_mutex_lock(&sum_mutex);

    // Open the file for reading
    int fd = open(FILE_NAME, O_RDONLY);
    // Unlock the mutex after opening the file
    pthread_mutex_unlock(&sum_mutex);

    // Check for file open errors
    if (fd == -1) {
        perror("Error opening file");
        exit(1);
    }

    // Buffer to read characters from the file
    char buffer[35000];
    ssize_t bytesRead;
    char number_str[3]; // Assuming the largest number has 3 digits
    int start = 0;
    int end = 0;

    // Array to store numbers from the file
    int array[5000]; // Size of the array (100 x 50)
    int index = 0; // Index to store elements in the array

    // Read characters from the file into the buffer
    while ((bytesRead = read(fd, buffer, sizeof(buffer))) > 0) {
        // Process each character in the buffer
        for (ssize_t i = 0; i < bytesRead; ++i) {
            int number;

            // If the character is a digit, add it to the number string
            if (isdigit(buffer[i])) {
                number_str[end++] = buffer[i];
            } else if (buffer[i] == ' ' || buffer[i] == '\n') {
                // If a space or newline is encountered, convert the number string to an integer
                if (end > start) {
                    number_str[end] = '\0';
                    number = atoi(number_str);
                    // Store the number in the array
                    array[index++] = number;
                }
                start = end = 0;
            }
        }
    }

    // Calculate the sum for the assigned lines in the array
    for (int i = thread_id; i < ROW; i += NUM_THREADS) {
        int local_sum = 0;
        // Sum the values in the assigned line
        for (int j = 0; j < COLS; ++j) {
            local_sum += array[i * COLS + j];
            printf("Thread %d Add Number: %d\n", thread_id + 1, array[i * COLS + j]);
        }

        // Update the global sum for this thread using mutex
        printf("Lock Mutex.\n");
        pthread_mutex_lock(&sum_mutex);
        sumPerThread[thread_id] += local_sum;
        sum += local_sum;
        pthread_mutex_unlock(&sum_mutex);
        printf("Free Mutex.\n");
    }

    // Update the number of lines read by this thread
    lines_read_by_thread[thread_id] = ROW / NUM_THREADS;

    // Close the file
    close(fd);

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
        scanf("%c", &response);
        // Check if the user's response is 'y' or 'Y'
        if (response == 'y' || response == 'Y') {
            // Destroy the mutex to release resources
            pthread_mutex_destroy(&sum_mutex);
            // Close the semaphore
            sem_close(sem_filelock);
            // Exit the program
            exit(0);
        }
    }
}
