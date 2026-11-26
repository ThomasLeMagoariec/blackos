#include "fat.h"
#include "disk.h"
#include "ctype.h"
#include "stdio.h"
#include "string.h"
#include <stdint.h>

static FAT_Data *g_Data;
static uint8_t			*g_Fat = NULL;
static uint32_t		g_DataSectionLba;
static DISK			*g_Disk = NULL;

#define MIN(min_a,min_b) (min_a < min_b) ? min_a : min_b

uint32_t align(uint32_t number, uint32_t alignTo)
{
	if (alignTo == 0)
		return number;

	uint32_t rem = number % alignTo;
	return (rem > 0) ? (number + alignTo - rem) : number;
}

static bool FAT_ReadBootSector(void)
{
	return DISK_ReadSectors(g_Disk, 0, 1, g_Data->BS.BootSectorBytes);
}

static bool FAT_ReadFat(void)
{
	return DISK_ReadSectors(g_Disk, g_Data->BS.BootSector.ReservedSectors, g_Data->BS.BootSector.SectorsPerFat, g_Fat);
}

bool FAT_intialize(DISK *disk)
{
	g_Disk = disk;

	g_Data = (FAT_Data*)malloc(sizeof(FAT_Data));
	if (!g_Data)
	{
		printf("FAT: failed to allocate data.\n");
		return false;
	}

	if (!FAT_ReadBootSector())
	{
		printf("FAT: failed to read boot sector\n");
		return false;
	}

	g_Fat = malloc(g_Data->BS.BootSector.SectorsPerFat * g_Data->BS.BootSector.BytesPerSector);

	if (!g_Fat)
	{
		printf("FAT: Failed to allocate enough memory.\n");
		free(g_Fat);
		free(g_Data);
		return false;
	}

	if  (!FAT_ReadFat())
	{

		printf("FAT: Failed to read FAT.\n");
		free(g_Fat);
		free(g_Data);
		return false;
	}

	uint32_t rootDirSize = sizeof(FAT_DirectoryEntry) * g_Data->BS.BootSector.DirEntryCount;
	uint32_t rootDirLba = g_Data->BS.BootSector.ReservedSectors + g_Data->BS.BootSector.SectorsPerFat * g_Data->BS.BootSector.FatCount;

	g_Data->RootDirectory.Opened = true;
	g_Data->RootDirectory.CurrentCluster = 0;
	g_Data->RootDirectory.CurrentSectorInCluster = 0;
	g_Data->RootDirectory.Public.Handle = ROOT_DIRECTORY_HANDLE;
	g_Data->RootDirectory.Public.IsDirectory = true;
	g_Data->RootDirectory.Public.Position = 0;
	g_Data->RootDirectory.Public.Size = sizeof(FAT_DirectoryEntry) * g_Data->BS.BootSector.DirEntryCount;

	if (!DISK_ReadSectors(g_Disk, rootDirLba, 1, g_Data->RootDirectory.Buffer))
	{
		printf("FAT: Failed to read RootDirectory.\n");
		free(g_Fat);
		free(g_Data);
		return false;
	}

	uint32_t rootDirSectors = (rootDirSize + g_Data->BS.BootSector.BytesPerSector - 1) / g_Data->BS.BootSector.BytesPerSector;
	g_DataSectionLba = rootDirLba + rootDirSectors;

	for (int i = 0; i < MAX_FILE_HANDLES; i++)
		g_Data->OpenedFiles[i].Opened = false;

	return true;
}

uint32_t FAT_ClusterToLba(uint32_t cluster)
{
	return g_DataSectionLba  + (cluster - 2) * g_Data->BS.BootSector.SectorsPerCluster;
}

FAT_File *FAT_OpenEntry(FAT_DirectoryEntry *entry)
{
	int handle = -1;

	for (int i = 0; i < MAX_FILE_HANDLES && handle < 0; i++)
	{
		if (!g_Data->OpenedFiles[i].Opened)
			handle = i;
	}

	if (handle < 0)
	{
		printf("FAT: out of handles (max: %d)", MAX_FILE_HANDLES);
		return NULL;
	}

	FAT_FileData *fd = &g_Data->OpenedFiles[handle];

	fd->Public.Handle = handle;
	fd->Public.IsDirectory = (entry->Attributes & FAT_ATTRIBUTE_DIRECTORY) != 0;
	fd->Public.Position = 0;
	fd->Public.Size = entry->Size;
	fd->FirstCluster = entry->FirstClusterLow + ((uint32_t)entry->FirstClusterHigh << 16);
	fd->CurrentCluster = fd->FirstCluster;
	fd->CurrentSectorInCluster = 0;

	if (!DISK_ReadSectors(g_Disk, FAT_ClusterToLba(fd->CurrentCluster), 1, fd->Buffer))
	{
		printf("FAT: failed to read file.\n");
		return NULL;
	}

	fd->Opened = true;
	return &fd->Public;
}


uint32_t FAT_NextCluster(uint32_t currentCluster)
{
	uint32_t fatIndex = currentCluster * 3 / 2;

	if (currentCluster % 2 == 0)
		return (*(uint16_t*)(g_Fat + fatIndex)) & 0x0FFF;
	else
		return (*(uint16_t*)(g_Fat + fatIndex)) >> 4;
}

uint32_t FAT_Read(FAT_File *file, uint32_t byteCount, void *out)
{

	FAT_FileData *fd = (file->Handle == ROOT_DIRECTORY_HANDLE) ? &g_Data->RootDirectory : &g_Data->OpenedFiles[file->Handle];
	uint8_t *u8out = (uint8_t*)out;
	byteCount = MIN(byteCount, fd->Public.Size - fd->Public.Position);

	while (byteCount > 0)
	{
		uint32_t leftInBuffer = SECTOR_SIZE - (fd->Public.Position % SECTOR_SIZE);
		uint32_t take = MIN(byteCount, leftInBuffer);

		memcpy(u8out, fd->Buffer +  fd->Public.Position % SECTOR_SIZE, take);
		u8out += take;
		fd->Public.Position += take;
		byteCount -= take;

		if (byteCount > 0)
		{
			if (fd->Public.Handle == ROOT_DIRECTORY_HANDLE)
			{
				++fd->CurrentCluster;
				if (!DISK_ReadSectors(g_Disk, fd->CurrentCluster, 1, fd->Buffer))
				{
					printf("FAT: read error.");
					break;
				}

			}
			else
			{
				if (++fd->CurrentSectorInCluster >= g_Data->BS.BootSector.SectorsPerCluster)
				{
					fd->CurrentSectorInCluster = 0;
					fd->CurrentCluster = FAT_NextCluster(fd->CurrentCluster);
				}

				if (fd->CurrentCluster >= 0xFF8)
				{
					printf("FAT: invalid next cluster.");
					break;
				}

				if (!DISK_ReadSectors(g_Disk, FAT_ClusterToLba(fd->CurrentCluster) + fd->CurrentSectorInCluster, 1, fd->Buffer))
				{
					printf("FAT: read error.");
					break;
				}
			}
		}
	}

	return u8out - (uint8_t*)out;

}


FAT_File *FAT_Open(const char *path)
{
	char name[MAX_PATH_SIZE];

	if (path[0] == '/')
		path++;

	FAT_File *current = &g_Data->RootDirectory.Public;
	bool isLast = false;
	FAT_DirectoryEntry *entry = malloc(sizeof(FAT_DirectoryEntry));


	while (*path) {
		isLast = false;
		const char *delim = strchr(path, '/');
		if (delim != NULL)
		{
			memcpy(name, path, delim - path);
			name[delim - path] = '\0';
			path = delim + 1;
		}
		else
		{
			uint8_t len = strlen((char*)path);
			memcpy(name, path, len);
			name[len] = '\0';
			path += len;
			isLast = true;
		}

		FAT_DirectoryEntry *entry = malloc(sizeof(FAT_DirectoryEntry));

		if (FAT_FindFile(current, name, entry))
		{
			FAT_Close(current);

			if (!isLast && (entry->Attributes & FAT_ATTRIBUTE_DIRECTORY) == 0)
			{
				printf("FAT: %s is not a directory.", name);
				return NULL;
			}

			current = FAT_OpenEntry(entry);
		}
		else
		{
			FAT_Close(current);
			printf("FAT: %s not found", name);
			return NULL;
		}
		free(entry);
	}


	return current;
}

bool FAT_ReadEntry(FAT_File *file, FAT_DirectoryEntry *entryOut)
{
	return FAT_Read(file, sizeof(FAT_DirectoryEntry), entryOut) == sizeof(FAT_DirectoryEntry);
}

void FAT_Close(FAT_File *file)
{
	if (file->Handle == ROOT_DIRECTORY_HANDLE)
	{
		file->Position = 0;
		g_Data->RootDirectory.CurrentCluster = g_Data->RootDirectory.FirstCluster;
	}
	else
	{
		g_Data->OpenedFiles[file->Handle].Opened = false;
	}
}

bool FAT_FindFile(FAT_File *file, const char *name, FAT_DirectoryEntry *entryOut)
{
	char fatName[11];
	const char *ext;
	FAT_DirectoryEntry *entry = malloc(sizeof(FAT_DirectoryEntry));

	memset(fatName, ' ', sizeof(fatName));

	ext = strchr(name, '.') + 1;
	if (ext == NULL)
		ext = name + sizeof(fatName);

	for (int i = 0; i < 8 && name + i < ext; i++)
	{
		if (isalpha(name[i]))
			fatName[i] = toupper(name[i]);
	}

	for (int i = 0; i < 3 && ext[i]; i++)
		fatName[i + 8] = ext[i];

	printf("\nfatName: %s\n", fatName);
	while (FAT_ReadEntry(file, entry))
	{
		if (memcmp(fatName, entry->Name, 11) == 0)
		{
			*entryOut = *entry;
			return true;
		}
	}
	free(entry);

	return false;
}

bool fs_read_block(uint32_t lba, uint16_t count, void *out)
{
	if (!g_Disk)
		return false;
	return DISK_ReadSectors(g_Disk, lba, count, out);
}

bool fs_write_block(uint32_t lba, uint16_t count, const void *in)
{
	if (!g_Disk)
		return false;
	return DISK_WriteSectors(g_Disk, lba, count, (void *)in);
}
