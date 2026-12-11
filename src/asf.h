// What WMVSlop reads from the start of a .wmv (ASF) file: playing time and format. Plain C, no console calls,
// so tools/asf_test.c runs the same code on the PC.
#ifndef WMVSLOP_ASF_H
#define WMVSLOP_ASF_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	uint32_t length_ms;     // playing time, 0 if not found or nonsensical
	uint32_t margin_ms;     // how long before its end a playlist would leave it (see video_length_ms's history)
	uint64_t file_bytes;    // from the header
	bool has_video;
	uint32_t video_fourcc;  // as read, first letter in the top byte: 'WMV3' = 0x574D5633
	uint32_t width;
	uint32_t height;
	bool has_audio;
	uint32_t audio_tag;     // WAVEFORMATEX format tag: 0x0161 WMA 9 Standard, 0x0162 WMA Pro, ...
} AsfInfo;

// Fills `info` from the first `bytes` bytes of a file. Anything not found is left 0 / false.
void asf_read_info(const uint8_t *head, uint32_t bytes, AsfInfo *info);

// Whether the format is one the dashboard has played without trouble: WMV9 Main/Simple ("WMV3") video no
// larger than 1920x1088, with WMA 7/8 or WMA 9 Standard audio or none. A file whose streams can't be found is
// let through (its format is unknown, not known to be bad). `why` gets a short reason when it isn't.
bool asf_known_good(const AsfInfo *info, const char **why);

#endif
