#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdbool.h>
#include <limits.h>
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>


#define MAX_FILES 256
#define MAX_FOUND_FILES 1024
#define MAX_OUTPUTLINE_LENGTH 9 + PATH_MAX + FILENAME_MAX // pid max length (32768) and two times ": "

// adds a line to the output buffer
void add_to_buffer(char* buffer[], int* count, const char* line) {
    if (*count < MAX_FOUND_FILES) {
        buffer[(*count)++] = strdup(line);
    } else {
        fprintf(stderr, "Output buffer full, cannot add more lines.\n");
    }
}

//check whether filename matches search criteria (especially if case_insensitive)
bool matches(const char *filename, const char *search, bool case_insensitive) 
{
    if (case_insensitive) {
        return strcasecmp(filename, search) == 0;
    }
    return strcmp(filename, search) == 0;
}

//search for files in directory
void search_directory(const char *dir_path, const char *filename, bool case_insensitive) 
{
    struct dirent *entry;
    DIR *dp = opendir(dir_path);
    if (dp == NULL) 
    {
        perror("opendir");
        return;
    }

    while ((entry = readdir(dp)) != NULL) 
    {
        if (entry->d_type == DT_REG) { //file
            if (matches(entry->d_name, filename, case_insensitive)) //if correct file found
            {
                char full_path[PATH_MAX];
                snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, entry->d_name);
                printf("%d: %s: %s\n", getpid(), filename, full_path);
            }
        } else if (entry->d_type == DT_DIR) { //directory
            if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") == 0) continue;//chk if current or parent directory
            
            char new_path[PATH_MAX];
            snprintf(new_path, sizeof(new_path), "%s/%s", dir_path, entry->d_name);
            search_directory(new_path, filename, case_insensitive); //recursive function calls
            
        }
    }
    closedir(dp);
}

int main(int argc, char *argv[]) {
    //initialise chk bool as false
    bool recursive = false;
    bool case_insensitive = false;

    char *search_path = NULL;
    char *file_names[MAX_FILES];
    int file_count = 0;

    char *output_buffer[MAX_FOUND_FILES];

    //determine booleans according to options in prompt
    int opt;
    while ((opt = getopt(argc, argv, "Ri")) != -1) 
    {
        switch (opt) 
        {
            case 'R':
                recursive = true;
                break;
            case 'i':
                case_insensitive = true;
                break;
            default:    //if invalid option
                fprintf(stderr, "Usage: %s [-R  ] [-i] searchpath filename1 [filename2] ... [filenameN]\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }

    //get searchpath (directory in which to search)
    if (optind < argc) 
    {
        search_path = argv[optind++];
    } else {
        fprintf(stderr, "Search path is required.\n");
        exit(EXIT_FAILURE);
    }

    //get filenames (files to search for)
    while (optind < argc) 
    {
        if (file_count < MAX_FILES) 
        {
            file_names[file_count++] = argv[optind++];
        } else {
            fprintf(stderr, "Too many filenames provided.\n");
            exit(EXIT_FAILURE);
        }
    }

    //fork child process for each filename
    for (int i = 0; i < file_count; i++) 
    {
        pid_t pid = fork();
        if (pid == 0) { //child process
            
            if (recursive) 
            {
                search_directory(search_path, file_names[i], case_insensitive);
            } else {
                //if not recursive, search only in specified directory
                DIR *dp = opendir(search_path);
                if (dp == NULL) 
                {
                    perror("opendir");
                    exit(EXIT_FAILURE);
                }
                struct dirent *entry;
                while ((entry = readdir(dp)) != NULL) 
                {
                    if (entry->d_type == DT_REG && matches(entry->d_name, file_names[i], case_insensitive)) 
                    {
                        char full_path[PATH_MAX];
                        snprintf(full_path, sizeof(full_path), "%s/%s", search_path, entry->d_name);
                        printf("%d: %s: %s\n", getpid(), file_names[i], full_path);
                    }
                }
                closedir(dp);
            }
            exit(EXIT_SUCCESS); //exit child process
        } else if (pid < 0) 
        {
            perror("fork");
            exit(EXIT_FAILURE);
        }
    }

    //parent process waits for all child processes
    while (wait(NULL) > 0);

    return 0;
}