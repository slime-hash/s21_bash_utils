#include "s21_grep.h"

#include <getopt.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>

static int add_str(char *dst, int size, const char *src) {
  int status = 1;

  int left = size - (int)strlen(dst) - 1;
  if (left <= 0) {
    status = 0;
  } else {
    strncat(dst, src, left);
  }

  return status;
}

static void append_pattern(char *pattern, int size, const char *add) {
  int ok = 1;

  if (!add || add[0] == '\0') ok = 0;

  if (ok && pattern[0] != '\0') ok = add_str(pattern, size, "|");
  if (ok) ok = add_str(pattern, size, "(");
  if (ok) ok = add_str(pattern, size, add);
  if (ok) ok = add_str(pattern, size, ")");
}

static int load_patterns_from_file(const char *path, char *pattern,
                                   int pattern_size) {
  int status = 1;
  FILE *fp = fopen(path, "r");

  if (!fp) {
    status = 0;
  } else {
    char line[1024];

    while (fgets(line, sizeof(line), fp)) {
      int len = (int)strlen(line);
      while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[len - 1] = '\0';
        len--;
      }
      if (line[0] != '\0') {
        append_pattern(pattern, pattern_size, line);
      }
    }

    fclose(fp);
  }

  return status;
}

static void print_prefix(const GrepOpt *o, const char *filename, int many_files,
                         int line_no) {
  if (many_files && !o->h) {
    printf("%s:", filename);
  }
  if (o->n) {
    printf("%d:", line_no);
  }
}

static int parse_args(int argc, char **argv, GrepOpt *o, char *pattern,
                      int pattern_size) {
  int status = 1;
  int c;

  while (status && (c = getopt(argc, argv, "e:ivclnhsf:o")) != -1) {
    switch (c) {
      case 'e':
        o->e = 1;
        append_pattern(pattern, pattern_size, optarg);
        break;
      case 'f':
        o->f = 1;
        if (!load_patterns_from_file(optarg, pattern, pattern_size)) {
          status = 0;
        }
        break;

      case 'i':
        o->i = 1;
        break;
      case 'v':
        o->v = 1;
        break;
      case 'c':
        o->c = 1;
        break;
      case 'l':
        o->l = 1;
        break;
      case 'n':
        o->n = 1;
        break;

      case 'h':
        o->h = 1;
        break;
      case 's':
        o->s = 1;
        break;
      case 'o':
        o->o = 1;
        break;

      default:
        status = 0;
        break;
    }
  }

  return status;
}

static int build_regex(regex_t *re, const GrepOpt *o, const char *pattern) {
  int status = 1;

  int flags = REG_EXTENDED;
  if (o->i) flags |= REG_ICASE;

  if (regcomp(re, pattern, flags) != 0) {
    status = 0;
  }

  return status;
}

static int match_line(regex_t *re, const char *line) {
  return regexec(re, line, 0, NULL, 0) == 0;
}

static void print_match(const GrepOpt *o, const char *filename, int many_files,
                        int line_no, const char *line) {
  print_prefix(o, filename, many_files, line_no);
  printf("%s", line);
}

static void print_o_matches(const GrepOpt *o, regex_t *re, const char *filename,
                            int many_files, int line_no, const char *line) {
  regmatch_t m[1];
  const char *p = line;

  while (regexec(re, p, 1, m, 0) == 0) {
    int start = (int)m[0].rm_so;
    int end = (int)m[0].rm_eo;

    print_prefix(o, filename, many_files, line_no);

    fwrite(p + start, 1, (size_t)(end - start), stdout);
    putchar('\n');

    if (end == 0) {
      p++;
      if (*p == '\0') break;
    } else {
      p += end;
    }
  }
}

static void process_file(const GrepOpt *o, regex_t *re, const char *filename,
                         int many_files) {
  FILE *fp = NULL;
  int need_close = 1;

  if (filename && strcmp(filename, "-") == 0) {
    fp = stdin;
    need_close = 0;
  } else {
    fp = fopen(filename, "r");
  }

  if (!fp) {
    if (!o->s) perror("s21_grep");
    return;
  }

  char buf[4096];
  int line_no = 1;
  int match_count = 0;

  while (fgets(buf, sizeof(buf), fp)) {
    int matched = match_line(re, buf);
    int ok = o->v ? !matched : matched;

    if (ok) {
      match_count++;

      if (o->l) {
        printf("%s\n", filename);
        break;
      }

      if (!o->c) {
        if (o->o && matched && !o->v) {
          print_o_matches(o, re, filename, many_files, line_no, buf);
        } else if (!o->o) {
          print_match(o, filename, many_files, line_no, buf);
        }
      }
    }

    line_no++;
  }

  if (o->c && !o->l) {
    if (many_files && !o->h) printf("%s:", filename);
    printf("%d\n", match_count);
  }

  if (need_close) fclose(fp);
}

int main(int argc, char **argv) {
  int status = 0;

  GrepOpt o = {0};
  char pattern[8192] = {0};

  if (!parse_args(argc, argv, &o, pattern, (int)sizeof(pattern))) {
    status = 1;
  } else {
    if (!o.e && !o.f) {
      if (optind < argc) {
        strncpy(pattern, argv[optind], (int)sizeof(pattern) - 1);
        pattern[sizeof(pattern) - 1] = '\0';
        optind++;
      } else {
        status = 1;
      }
    }

    if (status == 0) {
      regex_t re;
      if (!build_regex(&re, &o, pattern)) {
        status = 1;
      } else {
        int files_count = argc - optind;
        int many_files = (files_count > 1);

        if (files_count <= 0) {
          process_file(&o, &re, "-", 0);
        } else {
          for (int i = optind; i < argc; i++) {
            process_file(&o, &re, argv[i], many_files);
          }
        }

        regfree(&re);
      }
    }
  }

  return status;
}
