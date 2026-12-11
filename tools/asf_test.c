// PC test of src/asf.c: prints what the plugin would read from each .wmv and whether it would play it.
//   asf_test <file.wmv> ...
#include <stdio.h>

#include "../src/asf.h"

int main(int argc, char **argv)
{
	static uint8_t head[16384];
	for (int i = 1; i < argc; i++) {
		FILE *in = fopen(argv[i], "rb");
		if (!in) {
			printf("%s: can't open\n", argv[i]);
			continue;
		}
		const size_t bytes = fread(head, 1, sizeof(head), in);
		fclose(in);
		AsfInfo info;
		asf_read_info(head, (uint32_t)bytes, &info);
		const char *why;
		const bool good = asf_known_good(&info, &why);
		printf("%s\n  length %u ms, margin %u, video %d %c%c%c%c %ux%u, audio %d tag %04X -> %s %s\n", argv[i],
			info.length_ms, info.margin_ms, info.has_video, (char)(info.video_fourcc >> 24),
			(char)(info.video_fourcc >> 16), (char)(info.video_fourcc >> 8), (char)info.video_fourcc, info.width,
			info.height, info.has_audio, info.audio_tag, good ? "PLAY" : "SKIP", why);
	}
	return 0;
}
