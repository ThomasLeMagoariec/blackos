#include "disk.h"
#include "io.h"
#include <stdint.h>
#include "stdio.h"

#define ATA_PRIMARY_IO       0x1F0
#define ATA_PRIMARY_CONTROL  0x3F6
#define ATA_REG_DATA         (ATA_PRIMARY_IO + 0)
#define ATA_REG_ERROR        (ATA_PRIMARY_IO + 1)
#define ATA_REG_SECTOR_COUNT (ATA_PRIMARY_IO + 2)
#define ATA_REG_LBA_LOW      (ATA_PRIMARY_IO + 3)
#define ATA_REG_LBA_MID      (ATA_PRIMARY_IO + 4)
#define ATA_REG_LBA_HIGH     (ATA_PRIMARY_IO + 5)
#define ATA_REG_DRIVE        (ATA_PRIMARY_IO + 6)
#define ATA_REG_STATUS       (ATA_PRIMARY_IO + 7)
#define ATA_REG_COMMAND      ATA_REG_STATUS

#define ATA_STATUS_ERR  0x01
#define ATA_STATUS_DRQ  0x08
#define ATA_STATUS_SRV  0x10
#define ATA_STATUS_DF   0x20
#define ATA_STATUS_RDY  0x40
#define ATA_STATUS_BSY  0x80

static inline void ata_outb(uint16_t port, uint8_t value)
{
	__asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t ata_inb(uint16_t port)
{
	uint8_t value;
	__asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
	return value;
}

static inline uint16_t ata_inw(uint16_t port)
{
	uint16_t value;
	__asm__ volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
	return value;
}

static void ata_400ns_delay(void)
{
	ata_inb(ATA_PRIMARY_CONTROL);
	ata_inb(ATA_PRIMARY_CONTROL);
	ata_inb(ATA_PRIMARY_CONTROL);
	ata_inb(ATA_PRIMARY_CONTROL);
}

static bool ata_wait(uint8_t mask, uint8_t value)
{
	for (uint32_t timeout = 0; timeout < 1000000; ++timeout)
	{
		uint8_t status = ata_inb(ATA_REG_STATUS);
		if (status == 0 || (status & ATA_STATUS_ERR) != 0 ||
		    (status & ATA_STATUS_DF) != 0)
			return false;
		if ((status & mask) == value)
			return true;
	}
	return false;
}

static bool ata_read_lba28(uint32_t lba, uint8_t count, uint16_t *out)
{
	if (!ata_wait(ATA_STATUS_BSY, 0))
		return false;

	ata_outb(ATA_REG_DRIVE, 0xE0 | ((lba >> 24) & 0x0F));
	ata_outb(ATA_REG_SECTOR_COUNT, count);
	ata_outb(ATA_REG_LBA_LOW, (uint8_t)lba);
	ata_outb(ATA_REG_LBA_MID, (uint8_t)(lba >> 8));
	ata_outb(ATA_REG_LBA_HIGH, (uint8_t)(lba >> 16));
	ata_outb(ATA_REG_COMMAND, 0x20); /* READ SECTORS */
	ata_400ns_delay();

	for (uint8_t sector = 0; sector < count; ++sector)
	{
		if (!ata_wait(ATA_STATUS_BSY | ATA_STATUS_DRQ,
			      ATA_STATUS_DRQ))
			return false;

		for (uint16_t word = 0; word < 256; ++word)
			out[sector * 256 + word] = ata_inw(ATA_REG_DATA);
	}

	return true;
}

static bool ata_write_lba28(uint32_t lba, uint8_t count, const uint16_t *in)
{
	if (!ata_wait(ATA_STATUS_BSY, 0))
		return false;

	ata_outb(ATA_REG_DRIVE, 0xE0 | ((lba >> 24) & 0x0F));
	ata_outb(ATA_REG_SECTOR_COUNT, count);
	ata_outb(ATA_REG_LBA_LOW, (uint8_t)lba);
	ata_outb(ATA_REG_LBA_MID, (uint8_t)(lba >> 8));
	ata_outb(ATA_REG_LBA_HIGH, (uint8_t)(lba >> 16));
	ata_outb(ATA_REG_COMMAND, 0x30); /* WRITE SECTORS */
	ata_400ns_delay();

	for (uint8_t sector = 0; sector < count; ++sector)
	{
		if (!ata_wait(ATA_STATUS_BSY | ATA_STATUS_DRQ,
			      ATA_STATUS_DRQ))
			return false;

		for (uint16_t word = 0; word < 256; ++word)
			i686_outw(ATA_REG_DATA, in[sector * 256 + word]);
	}

	ata_outb(ATA_REG_COMMAND, 0xE7); /* CACHE FLUSH */
	if (!ata_wait(ATA_STATUS_BSY, 0))
		return false;

	return true;
}


bool DISK_initialize(DISK* disk, uint8_t driveNumber)
{
	i686_disableInterrupts();

	disk->id = driveNumber;
	disk->cylinders = 0;
	disk->sectors = 0;
	disk->heads = 0;

	/* Multiboot supplies a BIOS drive number: 0x80 is ATA primary master. */
	if (driveNumber != 0x80)
	{
		printf("DISK: unsupported drive 0x%x\n", driveNumber);
		return false;
	}

	/* Probe the selected device without using the BIOS. */
	/* This driver polls status instead of using the ATA IRQ. */
	ata_outb(ATA_PRIMARY_CONTROL, 0x02);
	ata_outb(ATA_REG_DRIVE, 0xE0);
	ata_outb(ATA_REG_SECTOR_COUNT, 0);
	ata_outb(ATA_REG_LBA_LOW, 0);
	ata_outb(ATA_REG_LBA_MID, 0);
	ata_outb(ATA_REG_LBA_HIGH, 0);
	ata_outb(ATA_REG_COMMAND, 0xEC); /* IDENTIFY */

	if (!ata_wait(ATA_STATUS_BSY | ATA_STATUS_DRQ, ATA_STATUS_DRQ))
	{
		return false;
	}

	/* Consume IDENTIFY data; this driver currently needs only LBA reads. */
	for (uint16_t word = 0; word < 256; ++word)
		(void)ata_inw(ATA_REG_DATA);

	return true;
}

bool DISK_ReadSectors(DISK* disk, uint32_t lba, uint16_t sectors, void *out)
{
	uint8_t *buffer = (uint8_t *)out;
	i686_disableInterrupts();

	while (sectors != 0)
	{
		uint8_t count = sectors > 127 ? 127 : sectors;
		bool success = false;

		for (int attempt = 0; attempt < 3 && !success; ++attempt)
			success = ata_read_lba28(lba, count, (uint16_t *)buffer);

		if (!success)
		{
			return false;
		}

		lba += count;
		sectors -= count;
		buffer += (uint32_t)count * 512;
	}

	return true;
}

bool DISK_WriteSectors(DISK* disk, uint32_t lba, uint16_t sectors, const void *in)
{
	const uint8_t *buffer = (const uint8_t *)in;
	i686_disableInterrupts();

	while (sectors != 0)
	{
		uint8_t count = sectors > 127 ? 127 : sectors;
		bool success = false;

		for (int attempt = 0; attempt < 3 && !success; ++attempt)
			success = ata_write_lba28(lba, count, (const uint16_t *)buffer);

		if (!success)
		{
			return false;
		}

		lba += count;
		sectors -= count;
		buffer += (uint32_t)count * 512;
	}

	return true;
}
