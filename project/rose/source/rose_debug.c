
/*
 *   Source [rose_debug.c]
 */

#include "rose_internal.h"

static const char*  rose__call_file = "unknown";
static int          rose__call_line = 0;
static ROSE_Track*  rose__tracks = nullptr;
static SDL_SpinLock rose__tracks_lock = 0;

static bool rose__track_matches(const ROSE_Track*, const ROSE_Track*);
static void rose__path_info(const char*);

// ReSharper disable once CppUseInternalLinkage
void ROSE__DebugCallSite(const char* file, const int line)
{
	rose__call_file = file;
	rose__call_line = line;
}

void ROSE__DebugTrackAdd(ROSE_Track* track, const char* kind)
{
	ROSE_ASSERT(track != nullptr);
	ROSE_ASSERT(kind != nullptr);
	
	SDL_LockSpinlock(&rose__tracks_lock);
	
	*track = (ROSE_Track) {
		.next  = rose__tracks,
		.prev  = nullptr,
		.kind  = kind,
		.file  = rose__call_file,
		.line  = rose__call_line,
		.count = 0u,
	};
	
	if (rose__tracks != nullptr) {
		rose__tracks->prev = track;
	}
	
	rose__tracks = track;
	
	SDL_UnlockSpinlock(&rose__tracks_lock);
	
	ROSE__DebugCallSite("unknown", 0);
}

void ROSE__DebugTrackRemove(const ROSE_Track* track)
{
	ROSE_ASSERT(track != nullptr);
	
	SDL_LockSpinlock(&rose__tracks_lock);
	
	if (track->prev != nullptr) {
		track->prev->next = track->next;
	} else {
		rose__tracks = track->next;
	}
	
	if (track->next != nullptr) {
		track->next->prev = track->prev;
	}
	
	SDL_UnlockSpinlock(&rose__tracks_lock);
}

void ROSE__DebugTrackReport(void)
{
	if (rose__tracks == nullptr) {
		return;
	}
	
	unsigned total = 0;
	
	for (const ROSE_Track* track = rose__tracks; track != nullptr; track = track->next) {
		ROSE_Track* first = rose__tracks;
		
		while (!rose__track_matches(first, track)) {
			first = first->next;
		}
		
		first->count++;
		total++;
	}
	
	fprintf(stderr, "> ROSE LEAK DETECTED\n");
	fprintf(stderr, "> MSSG: %u object(s) not destroyed before ROSE_Quit\n", total);
	
	for (const ROSE_Track* track = rose__tracks; track != nullptr; track = track->next) {
		if (track->count != 0) {
			fprintf(stderr, "> LEAK: %3u x %-7s created at %s:%d\n", track->count, track->kind, track->file, track->line);
		}
	}
	
	exit(EXIT_FAILURE);
}

void ROSE__DebugFileFail(const char* kind, const char* message, const char* path, const char* expr, const char* file, const int line)
{
	fprintf(stderr, "> %s CHECK FAILED\n", kind);
	fprintf(stderr, "> MSSG: %s\n", message);
	fprintf(stderr, "> PATH: %s\n", path);
	rose__path_info(path);
	fprintf(stderr, "> CALL: %s:%d\n", rose__call_file, rose__call_line);
	fprintf(stderr, "> EXPR: %s\n", expr);
	fprintf(stderr, "> FILE: %s\n", file);
	fprintf(stderr, "> LINE: %d\n", line);
	exit(EXIT_FAILURE);
}

static bool rose__track_matches(const ROSE_Track* track_a, const ROSE_Track* track_b)
{
	return
		track_a->line == track_b->line &&
		strcmp(track_a->file, track_b->file) == 0 &&
		strcmp(track_a->kind, track_b->kind) == 0;
}

static void rose__path_info(const char* path)
{
	SDL_PathInfo info;
	
	if (SDL_GetPathInfo(path, &info)) {
		if (info.type == SDL_PATHTYPE_DIRECTORY) {
			fprintf(stderr, "> INFO: this is a folder, not a file\n");
		} else {
			fprintf(stderr, "> INFO: the file exists, %llu bytes\n", (unsigned long long)info.size);
		}
		
		return;
	}
	
	char* folder;
	SDL_CHECK(folder = SDL_strdup(path));
	
	do {
		char* end = folder;
		
		for (char* character = folder; *character != '\0'; character++) {
			if (*character == '/' || *character == '\\') {
				end = character;
			}
		}
		
		*end = '\0';
	} while (folder[0] != '\0' && !SDL_GetPathInfo(folder, &info));
	
	if (folder[0] != '\0') {
		fprintf(stderr, "> INFO: no such file, nearest folder that exists: %s\n", folder);
	} else {
		fprintf(stderr, "> INFO: no such file\n");
	}
	
	SDL_free(folder);
}

