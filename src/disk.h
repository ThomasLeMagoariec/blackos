#ifndef DISK_H
#define DISK_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif


# define true 1
# define false 0

typedef struct {
	uint8_t		id;
	uint16_t	cylinders;
	uint16_t	sectors;
	uint16_t	heads;
} DISK;

bool DISK_initialize(DISK* disk, uint8_t driveNumber);
bool DISK_ReadSectors(DISK* disk, uint32_t lba, uint16_t sectors, void *out);
bool DISK_WriteSectors(DISK* disk, uint32_t lba, uint16_t sectors, const void *in);

#ifdef __cplusplus
}
#endif
#endif // DISK_H
