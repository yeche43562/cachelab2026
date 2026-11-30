// student id: 2025201854

#include <assert.h>
#include <getopt.h>
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

void printSummary(int hits, int misses, int evictions)
{
  printf("hits:%d misses:%d evictions:%d\n", hits, misses, evictions);
  FILE *output_fp = fopen(".csim_results", "w");
  assert(output_fp);
  fprintf(output_fp, "%d %d %d\n", hits, misses, evictions);
  fclose(output_fp);
}

void printHelp(const char *name)
{
  printf(
      "Usage: %s [-hv] -s <num> -E <num> -b <num> -t <file>\n"
      "Options:\n"
      "  -h         Print this help message.\n"
      "  -v         Optional verbose flag.\n"
      "  -s <num>   Number of set index bits.\n"
      "  -E <num>   Number of lines per set.\n"
      "  -b <num>   Number of block offset bits.\n"
      "  -t <file>  Trace file.\n\n"
      "Examples:\n"
      "  linux>  %s -s 4 -E 1 -b 4 -t traces/yi.trace\n"
      "  linux>  %s -v -s 8 -E 2 -b 4 -t traces/yi.trace\n",
      name, name, name);
}

typedef struct {
  uint64_t tag, last_used;
  bool dirty;
} Line;

typedef struct {
  int hits, misses, evictions;
  uint64_t clock, writebacks;
} Stats;

// A zero timestamp denotes an unused line. Every access gets a new timestamp.
static void access_block(Line *set, int ways, uint64_t tag, bool store,
                         Stats *stats, bool verbose)
{
  Line *victim = set;
  ++stats->clock;
  for (int i = 0; i < ways; ++i) {
    Line *line = &set[i];
    if (line->last_used && line->tag == tag) {
      ++stats->hits;
      line->last_used = stats->clock;
      line->dirty |= store;
      if (verbose) puts(" hit");
      return;
    }
    if (line->last_used < victim->last_used) victim = line;
  }
  ++stats->misses;
  if (verbose) printf(" miss");
  if (victim->last_used) {
    ++stats->evictions;
    stats->writebacks += victim->dirty;
    if (verbose) printf(" eviction");
  }
  *victim = (Line){tag, stats->clock, store};
  if (verbose) putchar('\n');
}

static int number(const char *arg)
{
  char *end;
  long value = strtol(arg, &end, 10);
  return end != arg && !*end && value >= 0 && value <= INT_MAX ? (int)value : -1;
}

int main(int argc, char *argv[])
{
  int s = -1, b = -1, ways = 0, opt;
  bool verbose = false;
  const char *path = NULL;
  while ((opt = getopt(argc, argv, "hvs:E:b:t:")) != -1) {
    switch (opt) {
      case 'h': printHelp(argv[0]); return 0;
      case 'v': verbose = true; break;
      case 's': s = number(optarg); break;
      case 'E': ways = number(optarg); break;
      case 'b': b = number(optarg); break;
      case 't': path = optarg; break;
      default: return 1;
    }
  }
  if (!path || optind != argc || ways < 1 || s < 0 || s >= 64 ||
      b < 0 || b >= 64 || s > 64 - b) {
    printHelp(argv[0]);
    return 1;
  }
  uint64_t sets = UINT64_C(1) << s;
  if (sets > SIZE_MAX / sizeof(Line) / ways) return 1;
  FILE *trace = fopen(path, "r");
  if (!trace) { perror(path); return 1; }
  Line *cache = calloc(sets * ways, sizeof(*cache));
  if (!cache) { perror("calloc"); fclose(trace); return 1; }
  Stats stats = {0};
  char op;
  uint64_t address;
  int size, reg_id, fields;
  while ((fields = fscanf(trace, " %c %" SCNx64 ",%d %d", &op, &address, &size, &reg_id)) == 4) {
    if (op != 'L' && op != 'S') break;
    uint64_t block = address >> b;
    size_t index = block & (sets - 1);
    if (verbose) printf("%c %" PRIx64 ",%d", op, address, size);
    access_block(cache + index * ways, ways, block >> s, op == 'S', &stats, verbose);
  }
  bool success = fields == EOF && !ferror(trace);
  free(cache);
  fclose(trace);
  if (!success) { fputs("Invalid trace\n", stderr); return 1; }
  printSummary(stats.hits, stats.misses, stats.evictions);
  return 0;
}
