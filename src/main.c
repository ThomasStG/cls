#include "../include/libs.h"
#include <grp.h>
#include <libc.h>
#include <pwd.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum flag_mask {
  ALL = 1 << 0,
  SORT = 1 << 1,
  AUTHOR = 1 << 2,
  ESCAPE = 1 << 3,
  COLUMNS = 1 << 4,
  DIRECTORY = 1 << 5,
  FULL_TIME = 1 << 6,
  LONG = 1 << 7,
  LONG_NO_OWNER = 1 << 8,
  GROUP_DIRS = 1 << 9,
  GROUPLESS = 1 << 10,
  HUMAN_READABLE_SIZE = 1 << 11,
  INDEX = 1 << 12,
  ALMOST_ALL = 1 << 13,
  SORT_BY_TIME = 1 << 14,
  NO_SORT = 1 << 15,
  ONE_PER_LINE = 1 << 16,
  REVERSE = 1 << 17,
  RECURSIVE = 1 << 18
};

void cls(DIR *, uint32_t, char *);
uint32_t parse_args(int argc, char **argv);
int ls(int argc, char **argv);

typedef struct {
  char *name;
  struct stat st;
} file_t;

char *base_path;

int main(int argc, char **argv) { return ls(argc, argv); }

int ls(int argc, char **argv) {
  char *dir = ".";
  base_path = dir;

  for (int i = 1; i < argc; i++) {
    if (argv[i][0] != '-') {
      dir = argv[i];
    }
  }
  uint32_t arg_int = parse_args(argc, argv);
  DIR *d = opendir(dir);
  if (d == NULL) {
    perror("opendir");
    return 1;
  }
  cls(d, arg_int, dir);

  closedir(d);
  return 0;
}

int max_width(file_t *files, int count) {
  int max = 0;
  for (int i = 0; i < count; i++) {
    if (strlen(files[i].name) > max) {
      max = strlen(files[i].name);
    }
  }
  return max;
}

int compare_by_name(const void *pa, const void *pb) {
  const file_t *a = pa;
  const file_t *b = pb;

  char a0 = a->name[0];
  char b0 = b->name[0];

  if (a0 < 'a' && a0 != '.')
    a0 += 32;
  if (b0 < 'a' && b0 != '.')
    b0 += 32;

  if (a0 != b0) {
    return (unsigned char)a0 - (unsigned char)b0;
  }

  return strcoll(a->name, b->name);
}

void reverse_files(file_t *files, int count) {
  for (int i = 0; i < count / 2; i++) {
    file_t tmp = files[i];
    files[i] = files[count - 1 - i];
    files[count - 1 - i] = tmp;
  }
}

int compare_by_ctime(const void *pa, const void *pb) {
  const file_t *a = pa;
  const file_t *b = pb;
  if (a->st.st_ctime < b->st.st_ctime)
    return -1;
  else if (a->st.st_ctime > b->st.st_ctime)
    return 1;
  return 0;
}
int compare_by_mtime(const void *pa, const void *pb) {
  const file_t *a = pa;
  const file_t *b = pb;
  if (a->st.st_mtime < b->st.st_mtime)
    return -1;
  else if (a->st.st_mtime > b->st.st_mtime)
    return 1;
  return 0;
}

int compare_by_size(const void *pa, const void *pb) {
  const file_t *a = pa;
  const file_t *b = pb;
  if (a->st.st_size < b->st.st_size)
    return -1;
  else if (a->st.st_size > b->st.st_size)
    return 1;
  return 0;
}

void sort_by_name(file_t *files, int count) {
  qsort(files, count, sizeof(file_t), compare_by_name);
}

void files_sort(file_t *files, int count, uint32_t flags) {
  if (flags & NO_SORT) {
    return;
  } else if (flags & SORT_BY_TIME) {
    qsort(files, count, sizeof(file_t), compare_by_ctime);
  } else if (flags & SORT) {
    qsort(files, count, sizeof(file_t), compare_by_size);
  } else {
    qsort(files, count, sizeof(file_t), compare_by_name);
  }

  if (flags & REVERSE) {
    reverse_files(files, count);
  }
}

void files_first(file_t *files, int count) {
  file_t tmp[count];
  int idx = 0;

  // First pass: regular files (non-directories)
  for (int i = 0; i < count; i++) {
    if (!S_ISDIR(files[i].st.st_mode)) {
      tmp[idx++] = files[i];
    }
  }

  // Second pass: directories
  for (int i = 0; i < count; i++) {
    if (S_ISDIR(files[i].st.st_mode)) {
      tmp[idx++] = files[i];
    }
  }

  // Copy back
  for (int i = 0; i < count; i++) {
    files[i] = tmp[i];
  }
}

file_t *make_file(struct dirent *dr, char *base_path) {
  struct stat s;
  char *path = malloc(strlen(base_path) + strlen(dr->d_name) + 2);
  sprintf(path, "%s/%s", base_path, dr->d_name);
  if (stat(path, &s) == -1) {
    perror("stat");
    free(path);
    return NULL;
  }
  file_t *f = malloc(sizeof(file_t));
  if (!f) {
    return NULL;
  }
  f->name = strdup(dr->d_name);
  f->st = s;

  free(path);
  return f;
}

int should_print(file_t *f, uint32_t flags) {
  if (!(flags & ALL) && !(flags & ALMOST_ALL)) {
    if (f->name[0] == '.')
      return 0;
  }

  if (flags & ALMOST_ALL) {
    if (strcmp(f->name, ".") == 0 || strcmp(f->name, "..") == 0)
      return 0;
  }

  if (flags & DIRECTORY) {
    if (!S_ISDIR(f->st.st_mode))
      return 0;
  }

  return 1;
}

void print_long_file(file_t f, int max_group_len, int max_name_len,
                     int max_size_len) {
  char line[1024];
  struct stat s = f.st;
  char perms[] = "----------";
  if (S_ISDIR(s.st_mode))
    perms[0] = 'd';
  else if (S_ISLNK(s.st_mode))
    perms[0] = 'l';
  else if (S_ISCHR(s.st_mode))
    perms[0] = 'c';
  else if (S_ISBLK(s.st_mode))
    perms[0] = 'b';
  else if (S_ISFIFO(s.st_mode))
    perms[0] = 'p';
  else if (S_ISSOCK(s.st_mode))
    perms[0] = 's';
  if ((s.st_mode & S_IRUSR) != 0) {
    perms[1] = 'r';
  }
  if ((s.st_mode & S_IWUSR) != 0) {
    perms[2] = 'w';
  }
  if ((s.st_mode & S_IXUSR) != 0) {
    perms[3] = 'x';
  }
  if ((s.st_mode & S_IRGRP) != 0) {
    perms[4] = 'r';
  }
  if ((s.st_mode & S_IWGRP) != 0) {
    perms[5] = 'w';
  }
  if ((s.st_mode & S_IXGRP) != 0) {
    perms[6] = 'x';
  }
  if ((s.st_mode & S_IROTH) != 0) {
    perms[7] = 'r';
  }
  if ((s.st_mode & S_IWOTH) != 0) {
    perms[8] = 'w';
  }
  if ((s.st_mode & S_IXOTH) != 0) {
    perms[9] = 'x';
  }

  if (s.st_mode & S_ISUID) {
    perms[3] = (perms[3] == 'x') ? 's' : 'S';
  }
  if (s.st_mode & S_ISGID) {
    perms[6] = (perms[6] == 'x') ? 's' : 'S';
  }
  if (s.st_mode & S_ISVTX) {
    perms[9] = (perms[9] == 'x') ? 't' : 'T';
  }

  time_t time = s.st_ctime;
  char time_str[16];
  struct tm ts;
  localtime_r(&time, &ts);
  strftime(time_str, sizeof(time_str), "%b %d %H:%M", &ts);

  long links = s.st_nlink;

  struct passwd *pw = getpwuid(s.st_uid);
  struct group *gr = getgrgid(s.st_gid);

  char *username = pw ? pw->pw_name : "unknown";
  char *group_name = gr ? gr->gr_name : "unknown";

  snprintf(line, sizeof(line), "%s%2lu %-*s  %-*s %*lld %s %s", perms,
           (unsigned long)s.st_nlink, max_name_len, username, max_group_len,
           group_name, max_size_len, (long long)s.st_size, time_str, f.name);

  printf("%s\n", line);
}

void print_long(file_t *files, int count, uint32_t flags) {
  int max_name_len = 0;
  int max_group_len = 0;
  int max_size_len = 0;
  int max_size = 0;
  for (int i = 0; i < count; i++) {

    struct passwd *pw = getpwuid(files[i].st.st_uid);
    struct group *gr = getgrgid(files[i].st.st_gid);
    if (pw) {
      if (strlen(pw->pw_name) > max_group_len) {
        max_group_len = strlen(pw->pw_name);
      }
    }
    if (gr) {
      if (strlen(gr->gr_name) > max_group_len) {
        max_group_len = strlen(gr->gr_name);
      }
    }
    long long size = files[i].st.st_size;

    if (size > max_size) {
      max_size = size;

      long long tmp = size;
      max_size_len = 1;

      while (tmp >= 10) {
        tmp /= 10;
        max_size_len++;
      }
    }
  }
  for (int i = 0; i < count; i++) {
    if (!should_print(&files[i], flags)) {
      continue;
    }
    if ((flags & RECURSIVE) && S_ISDIR(files[i].st.st_mode)) {
      if (strcmp(files[i].name, ".") == 0 || strcmp(files[i].name, "..") == 0) {
        continue;
      }

      char path[PATH_MAX];
      snprintf(path, sizeof(path), "%s/%s", base_path, files[i].name);

      printf("\n%s:\n", path);

      char *argv[] = {"cls", path, NULL};
      ls(2, argv);
    }
    print_long_file(files[i], max_group_len, max_name_len, max_size_len);
  }
}

void print_column(file_t *files, int count, uint32_t flags, int max_width) {
  struct winsize w;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) != 0 || w.ws_col == 0) {
    w.ws_col = 80;
  }

  int col_width = max_width + 2;
  int cols = w.ws_col / col_width;

  if (cols == 0)
    cols = 1;

  int col = 0;

  for (int i = 0; i < count; i++) {
    if (!should_print(&files[i], flags)) {
      continue;
    }
    int rows = (count + cols - 1) / cols;
    for (int r = 0; r < rows; r++) {
      for (int c = 0; c < cols; c++) {
        int i = c * rows + r;
        if (i >= count)
          continue;

        if (!should_print(&files[i], flags))
          continue;

        printf("%-*s", col_width, files[i].name);
      }
      printf("\n");
    }
    if ((flags & RECURSIVE) && S_ISDIR(files[i].st.st_mode)) {
      if (strcmp(files[i].name, ".") == 0 || strcmp(files[i].name, "..") == 0) {
        continue;
      }

      char path[PATH_MAX];
      snprintf(path, sizeof(path), "%s/%s", base_path, files[i].name);

      printf("\n%s:\n", path);

      char *argv[] = {"cls", path, NULL};
      ls(2, argv);
    }
  }

  if (col % cols != 0) {
    printf("\n");
  }
}

void print_simple(file_t *files, int count, uint32_t flags, int max_width) {
  for (int i = 0; i < count; i++) {
    if (!should_print(&files[i], flags)) {
      continue;
    }
    if (S_ISDIR(files[i].st.st_mode) && flags & RECURSIVE) {
      printf("%s/\n", files[i].name);
    }

    else if (flags & ONE_PER_LINE) {
      printf("%s\n", files[i].name);
    } else {
      printf("%-*s ", max_width, files[i].name);
    }
  }

  printf("\n");
}

void print_files(file_t *files, int count, uint32_t flags, int max_width) {
  files_sort(files, count, flags);
  if (flags & RECURSIVE) {
    files_first(files, count);
  }
  if (flags & DIRECTORY) {
  }
  if (flags & LONG) { // LONG Format
    print_long(files, count, flags);
  } else if (flags & COLUMNS) { // Columnar format
    print_column(files, count, flags, max_width);
  } else {
    print_simple(files, count, flags, max_width);
  }
}

void cls(DIR *d, uint32_t flags, char *base_path) {
  struct dirent *dr;
  int max = 1024;
  file_t *files = calloc(max, sizeof(file_t));
  int count = 0;
  while ((dr = readdir(d)) != NULL) {
    if (count == max) {
      max *= 2;
      file_t *tmp = realloc(files, max * sizeof(file_t));
      if (!tmp) {
        perror("realloc");
        break;
      }
      files = tmp;
    }
    file_t *f = make_file(dr, base_path);
    if (!f) {
      continue;
    }
    files[count++] = *f;
    free(f);
  }
  sort_by_name(files, count);

  int col_width = max_width(files, count);

  print_files(files, count, flags, col_width);

  for (int i = 0; i < count; i++) {
    free(files[i].name);
  }
  free(files);
}

bool prefix(const char *pre, const char *str) {
  return strncmp(pre, str, strlen(pre)) == 0 ? true : false;
}

static void parse_short_option(const char *arg, uint32_t *flags) {
  for (int j = 1, n = strlen(arg); j < n; j++) {
    switch (arg[j]) {
      break;
    case 'a':
      *flags |= ALL;
      break;
    case 'A':
      *flags |= ALMOST_ALL;
      break;
    case 'c':
      *flags |= SORT_BY_TIME;
      break;
    case 'C':
      *flags |= ALL;
      break;
    case 'd':
      *flags |= DIRECTORY;
      break;
    case 'f':
      *flags |= ALL;
      *flags |= NO_SORT;
      break;
    case 'l':
      *flags |= LONG;
      break;
    case 'r':
      *flags |= REVERSE;
      break;
    case 'R':
      *flags |= RECURSIVE;
      break;
    case 'S':
      *flags |= SORT;
      break;
    case 't':
      *flags |= SORT_BY_TIME;
      break;
    case '1':
      *flags |= ONE_PER_LINE;
      break;
    }
  }
}

static void parse_long_option(const char *arg, uint32_t *flags) {
  if (strcmp(arg, "--all") == 0) {
    *flags |= ALL;
  } else if (strcmp(arg, "--almost-all") == 0) {
    *flags |= ALMOST_ALL;
  } else if (strcmp(arg, "--sort") == 0) {
    *flags |= SORT;
  } else if (strcmp(arg, "--author") == 0) {
    *flags |= AUTHOR;
  } else if (strcmp(arg, "--escape") == 0) {
    *flags |= ESCAPE;
  } else if (strcmp(arg, "--columns") == 0) {
    *flags |= COLUMNS;
  } else if (strcmp(arg, "--directory") == 0) {
    *flags |= DIRECTORY;
  } else if (strcmp(arg, "--full-time") == 0) {
    *flags |= FULL_TIME;
  } else if (strcmp(arg, "--long") == 0) {
    *flags |= LONG;
  } else if (strcmp(arg, "--no-owner") == 0) {
    *flags |= LONG_NO_OWNER;
  } else if (strcmp(arg, "--group-directories-first") == 0) {
    *flags |= GROUP_DIRS;
  } else if (strcmp(arg, "--group-less") == 0) {
    *flags |= GROUPLESS;
  } else if (strcmp(arg, "--human-readable") == 0) {
    *flags |= HUMAN_READABLE_SIZE;
  } else if (strcmp(arg, "--index") == 0) {
    *flags |= INDEX;
  } else if (strcmp(arg, "--reverse") == 0) {
    *flags |= REVERSE;
  } else if (strcmp(arg, "--recursive") == 0) {
    *flags |= RECURSIVE;
  }
}

uint32_t parse_args(int argc, char **argv) {
  uint32_t arg_bools = 0;
  for (int i = 1; i < argc; i++) {
    if (prefix("--", argv[i])) {
      parse_long_option(argv[i], &arg_bools);
    } else {
      parse_short_option(argv[i], &arg_bools);
    }
  }
  return arg_bools;
}
