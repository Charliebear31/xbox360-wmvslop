// ASF (.wmv) header reading. Object layout from the ASF specification: every object is a 16-byte GUID and an
// 8-byte size, then its fields, all little-endian.
#include "asf.h"

static const uint8_t FILE_PROPERTIES[16] = { 0xA1, 0xDC, 0xAB, 0x8C, 0x47, 0xA9, 0xCF, 0x11,
	0x8E, 0xE4, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65 };
static const uint8_t STREAM_PROPERTIES[16] = { 0x91, 0x07, 0xDC, 0xB7, 0xB7, 0xA9, 0xCF, 0x11,
	0x8E, 0xE6, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65 };
static const uint8_t VIDEO_MEDIA[16] = { 0xC0, 0xEF, 0x19, 0xBC, 0x4D, 0x5B, 0xCF, 0x11,
	0xA8, 0xFD, 0x00, 0x80, 0x5F, 0x5C, 0x44, 0x2B };
static const uint8_t AUDIO_MEDIA[16] = { 0x40, 0x9E, 0x69, 0xF8, 0x4D, 0x5B, 0xCF, 0x11,
	0xA8, 0xFD, 0x00, 0x80, 0x5F, 0x5C, 0x44, 0x2B };

static bool same16(const uint8_t *a, const uint8_t *b)
{
	for (int i = 0; i < 16; i++) {
		if (a[i] != b[i])
			return false;
	}
	return true;
}

static uint32_t le16(const uint8_t *p)
{
	return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

static uint32_t le32(const uint8_t *p)
{
	return le16(p) | le16(p + 2) << 16;
}

static uint64_t le64(const uint8_t *p)
{
	return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32;
}

void asf_read_info(const uint8_t *head, uint32_t bytes, AsfInfo *info)
{
	*info = (AsfInfo){ 0 };
	for (uint32_t at = 0; at + 16 <= bytes; at++) {
		if (at + 104 <= bytes && same16(head + at, FILE_PROPERTIES) && !info->length_ms) {
			// Size (8), file ID (16), file size (8), creation date (8), packets (8), play duration in 100 ns
			// (8), send duration (8), preroll in ms (8); the play duration includes the preroll.
			const uint64_t play = le64(head + at + 64) / 10000;
			const uint64_t preroll = le64(head + at + 80);
			info->file_bytes = le64(head + at + 40);
			// Between two seconds and a day.
			if (play > preroll && play - preroll >= 2000 && play - preroll <= 86400000) {
				const uint32_t length = (uint32_t)(play - preroll);
				uint64_t margin = info->file_bytes ? (uint64_t)length * 0x200000 / info->file_bytes + 1500 : 3000;
				if (margin < 3000)
					margin = 3000;
				if (margin > length / 2)
					margin = length / 2;
				info->length_ms = length;
				info->margin_ms = (uint32_t)margin;
			}
		}
		if (at + 82 <= bytes && same16(head + at, STREAM_PROPERTIES)) {
			// Stream type GUID (16) at +24, error correction GUID (16), time offset (8), type-specific length (4),
			// error correction length (4), flags (2), reserved (4); type-specific data at +78.
			const uint8_t *type = head + at + 24;
			const uint8_t *data = head + at + 78;
			if (same16(type, VIDEO_MEDIA) && !info->has_video && at + 109 <= bytes) {
				// Encoded width (4), height (4), flags (1), format data size (2), then a BITMAPINFOHEADER:
				// size (4), width (4), height (4), planes (2), bit count (2), compression (4) at +27.
				info->has_video = true;
				info->width = le32(data);
				info->height = le32(data + 4);
				const uint8_t *fourcc = data + 27;
				info->video_fourcc = (uint32_t)fourcc[0] << 24 | (uint32_t)fourcc[1] << 16
					| (uint32_t)fourcc[2] << 8 | fourcc[3];
			} else if (same16(type, AUDIO_MEDIA) && !info->has_audio) {
				// A WAVEFORMATEX, its format tag first.
				info->has_audio = true;
				info->audio_tag = le16(data);
			}
		}
	}
}

bool asf_known_good(const AsfInfo *info, const char **why)
{
	*why = "";
	if (!info->has_video && !info->has_audio)
		return true;
	if (!info->has_video) {
		*why = "no video stream";
		return false;
	}
	if (info->video_fourcc != 0x574D5633) {
		*why = info->video_fourcc == 0x57564331 ? "VC-1 Advanced (WVC1) video" : "video is not WMV9 (WMV3)";
		return false;
	}
	if (info->width > 1920 || info->height > 1088) {
		*why = "larger than 1920x1080";
		return false;
	}
	if (info->has_audio && info->audio_tag != 0x0160 && info->audio_tag != 0x0161) {
		*why = info->audio_tag == 0x0162 ? "WMA Pro audio"
			: info->audio_tag == 0x0163 ? "WMA Lossless audio" : "audio is not WMA 9 Standard";
		return false;
	}
	return true;
}
