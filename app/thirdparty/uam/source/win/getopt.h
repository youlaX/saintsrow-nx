#pragma once
// saintsrow-nx (2026-12-20): a small getopt_long for the MSVC-ABI host build of the uam tool (Windows has no
// <getopt.h>). Enough for main.cpp: short options with arguments ("-o x" or "-ox"), long options ("--out x" or
// "--out=x"), and the first non-option argument left at optind.
#include <cstring>

#define no_argument 0
#define required_argument 1
#define optional_argument 2

struct option {
	const char *name;
	int has_arg;
	int *flag;
	int val;
};

static char *optarg = nullptr;
static int optind = 1;

static inline int getopt_long(int argc, char *const argv[], const char *shortopts, const struct option *longopts,
                              int *longindex)
{
	optarg = nullptr;
	if (optind >= argc)
		return -1;
	char *arg = argv[optind];
	if (arg[0] != '-' || arg[1] == '\0')
		return -1;
	if (std::strcmp(arg, "--") == 0) {
		++optind;
		return -1;
	}
	if (arg[1] == '-') {
		const char *name = arg + 2;
		const char *eq = std::strchr(name, '=');
		const size_t len = eq ? size_t(eq - name) : std::strlen(name);
		for (int i = 0; longopts[i].name; ++i) {
			if (std::strlen(longopts[i].name) != len || std::strncmp(longopts[i].name, name, len) != 0)
				continue;
			if (longindex)
				*longindex = i;
			++optind;
			if (longopts[i].has_arg != no_argument) {
				if (eq)
					optarg = const_cast<char *>(eq + 1);
				else if (longopts[i].has_arg == required_argument) {
					if (optind >= argc)
						return '?';
					optarg = argv[optind++];
				}
			}
			if (longopts[i].flag) {
				*longopts[i].flag = longopts[i].val;
				return 0;
			}
			return longopts[i].val;
		}
		++optind;
		return '?';
	}
	const char c = arg[1];
	const char *spec = std::strchr(shortopts, c);
	++optind;
	if (!spec)
		return '?';
	if (spec[1] == ':') {
		if (arg[2])
			optarg = arg + 2;
		else if (optind < argc)
			optarg = argv[optind++];
		else
			return '?';
	}
	return c;
}
