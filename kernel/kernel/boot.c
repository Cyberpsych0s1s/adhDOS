#include <kernel/boot.h>
#include <kernel/log.h>
#include <string.h>

static bool reveal = true;
bool boot_reveal_enabled(void) { return reveal; }

// Consume the Multiboot string before the allocator can reuse loader memory.
// Keep no pointers to it, and reject a truncated last token.
void boot_parse(const char *line) {
  if (!line) return;
  unsigned i = 0;
  while (i < 256 && line[i]) {
    if (line[i] == ' ' || line[i] == '\t') { i++; continue; }
    unsigned start = i;
    while (i < 256 && line[i] && line[i] != ' ' && line[i] != '\t') i++;
    if (i == 256) break;
#define OPTION(s) (i - start == sizeof(s) - 1 && !memcmp(line + start, s, sizeof(s) - 1))
    if (OPTION("quiet") || OPTION("log=warn")) log_set_level(LOG_WARN);
    else if (OPTION("log=error")) log_set_level(LOG_ERROR);
    else if (OPTION("log=info")) log_set_level(LOG_INFO);
    else if (OPTION("log=debug")) log_set_level(LOG_DEBUG);
    else if (OPTION("reveal=off")) reveal = false;
    else if (OPTION("reveal=on")) reveal = true;
    else if (line[start] != '/') KWARN("Ignoring unknown boot option at byte %u\n", start);
#undef OPTION
  }
  if (i == 256) KWARN("Boot command line exceeds 255 bytes\n");
}
