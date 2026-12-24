#!/bin/sh
# which libc APIs / constants the target sources use (to know which QNX ABI details matter)
cd /w/aad/src
F="cluster/j29_client.cpp cluster/j29_display.cpp cluster/nav_core.cpp cluster/hud6wa_display.cpp cluster/hud_terminal.cpp
   most/client.cpp dsi_client.cpp cluster/*.hpp most/*.hpp nbt_env.hpp nbt_paths.hpp aa_proto.hpp log_privacy.hpp
   cluster/profiles/*.hpp"
grep -ohE '\b(stat|fstat|lstat|mkdir|poll|select|socket|connect|bind|listen|accept|setsockopt|getsockopt|sigaction|signal|kill|posix_spawn[a-z_]*|waitpid|fcntl|inet_[a-z]+|htons|htonl|ntohs|ntohl|sched_[a-z]+|pthread_[a-z_]+|clock_gettime|gettimeofday|localtime_r|localtime|strftime|time|nanosleep|usleep|sleep|pipe|read|write|open|close|unlink|rename|access|getpid|getenv|setenv|readlink|opendir|readdir|fopen|fclose|fgets|fprintf|vfprintf|vsnprintf|snprintf|sscanf|strtol|strtoul|strtod|atoi|atof|qsort|abort|exit|_exit|isatty|dup2|execv[a-z]*|realpath|strerror|memmove|strncpy|strchr|strrchr|strstr|strncmp|strcasecmp|strncasecmp|toupper|tolower|isdigit|isspace|isalpha|isprint|sqrt|floor|ceil|fabs|round|lround|atan2|sin|cos|pow|fmod|dlopen|dlsym|dlerror|mmap|sysconf)\(' $F | sort | uniq -c | sort -rn
echo ---- constants
grep -ohE '\b(E[A-Z]{3,}|O_[A-Z]+|F_[A-Z]+|FD_CLOEXEC|S_I[A-Z]+|SIG[A-Z]+|SA_[A-Z]+|POLL[A-Z]+|AF_[A-Z]+|SOCK_[A-Z]+|IPPROTO_[A-Z]+|TCP_[A-Z]+|SOL_[A-Z]+|SO_[A-Z]+|MSG_[A-Z]+|CLOCK_[A-Z]+|PTHREAD_[A-Z_]+|WNOHANG|RTLD_[A-Z]+|SEEK_[A-Z]+|INADDR_[A-Z]+)\b' $F | sort | uniq -c | sort -rn
echo ---- st_ fields
grep -ohE '\.st_[a-z]+|->st_[a-z]+' $F | sort | uniq -c
