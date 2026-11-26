#ifndef FAT_H
#define FAT_H

#include "disk.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SECTOR_SIZE				512
#define MAX_PATH_SIZE			256
#define MAX_FILE_HANDLES		10
#define ROOT_DIRECTORY_HANDLE	-1

#pragma pack(push, 1)
typedef struct {
	uint8_t		BootJumpInstruction[3];
	uint8_t		OemIdentifier[8];
	uint16_t	BytesPerSector;
	uint8_t		SectorsPerCluster;
	uint16_t	ReservedSectors;
	uint8_t		FatCount;
	uint16_t	DirEntryCount;
	uint16_t	TotalSectors;
	uint8_t		MediaDescriptionType;
	uint16_t	SectorsPerFat;
	uint16_t	SectorsPerTrack;
	uint16_t	Heads;
	uint32_t	HiddenSectors;
	uint32_t	LargeSectorCount;

	// extended boot record
	uint8_t		DriveNumber;
	uint8_t		_Reserved;
	uint8_t		Signature;
	uint32_t	VolumeID;
	uint8_t		VolumeLabel[11];
	uint8_t		SystemID[8];
} __attribute__((packed)) FAT_BootSector;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct {
	uint8_t		Name[11];
	uint8_t		Attributes;
	uint8_t		_Reserved;
	uint8_t		CreatedTimeTenths;
	uint16_t	CreatedTime;
	uint16_t	CreatedDate;
	uint16_t	AccessedDate;
	uint16_t	FirstClusterHigh;
	uint16_t	ModifiedTime;
	uint16_t	ModifiedDate;
	uint16_t	FirstClusterLow;
	uint32_t	Size;

} __attribute__((packed)) FAT_DirectoryEntry;
#pragma pack(pop)

typedef struct {
	int Handle;
	bool IsDirectory;
	uint32_t Position;
	uint32_t Size;
} FAT_File;

typedef struct {
	FAT_File Public;
	bool Opened;
	uint32_t FirstCluster;
	uint32_t CurrentCluster;
	uint32_t CurrentSectorInCluster;
	uint8_t Buffer[SECTOR_SIZE];
} FAT_FileData;

typedef struct
{
	union
	{
		FAT_BootSector BootSector;
		uint8_t BootSectorBytes[SECTOR_SIZE];
	} BS;

	FAT_FileData RootDirectory;
	FAT_FileData OpenedFiles[MAX_FILE_HANDLES];
} FAT_Data;

enum FAT_Attributes
{
	FAT_ATTRIBUTE_READ_ONLY	= 0x01,
	FAT_ATTRIBUTE_HIDDEN	= 0x02,
	FAT_ATTRIBUTE_SYSTEM	= 0x04,
	FAT_ATTRIBUTE_VOLUME_ID	= 0x08,
	FAT_ATTRIBUTE_DIRECTORY	= 0x10,
	FAT_ATTRIBUTE_ARCHIVE	= 0x20,
	FAT_ATTRIBUTE_LFN		= FAT_ATTRIBUTE_READ_ONLY | FAT_ATTRIBUTE_HIDDEN | FAT_ATTRIBUTE_SYSTEM | FAT_ATTRIBUTE_VOLUME_ID,
};

bool FAT_intialize(DISK* disk);
FAT_File *FAT_OpenEntry(FAT_DirectoryEntry *entry);
FAT_File *FAT_Open(const char *path);
uint32_t FAT_Read(FAT_File *file, uint32_t byteCount, void *out);
bool FAT_ReadEntry(FAT_File *file, FAT_DirectoryEntry *entryOut);
void FAT_Close(FAT_File *file);
bool FAT_FindFile(FAT_File *file, const char *name, FAT_DirectoryEntry *entryOut);

bool fs_read_block(uint32_t lba, uint16_t count, void *out);
bool fs_write_block(uint32_t lba, uint16_t count, const void *in);


#ifdef __cplusplus
}
#endif
#endif  // FAT_H
