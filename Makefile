CC = gcc
CFLAGS = -Wall -Wextra -O2
LIBS = -lcurl

# Targets
ALL = f1_lookup f1_analyzer f1_explorer

all: $(ALL)

f1_lookup: basic_f1_driver_lookup.c cJSON.c
	$(CC) $(CFLAGS) $^ -o $@ $(LIBS)

f1_analyzer: f1_driver_analyzer.c cJSON.c
	$(CC) $(CFLAGS) $^ -o $@ $(LIBS)

f1_explorer: f1_gp_explorer.c cJSON.c
	$(CC) $(CFLAGS) $^ -o $@ $(LIBS)

clean:
	rm -f $(ALL) *.exe

.PHONY: all clean
