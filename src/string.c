#include "string.h"

extern void* malloc(uint32_t blocks);

int memcmp(const void *s1, const void *s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        size_t delta = *(unsigned char*)s1++ - *(unsigned char*)s2++;

        if (delta) return delta;
    }

    return 0;
}


void* memcpy( void* destination, const void* source, size_t size ) {
    char* d = (char*)destination;
    const char* s = (const char*)source;
    for (size_t i = 0; i < size; i++) {
        d[i] = s[i];
    }

    return destination;
}

void *memset(void *ptr, int c, size_t n)
{
    unsigned char *bytes = ptr;
    for (size_t i = 0; i < n; i++)
        bytes[i] = (unsigned char)c;
    return ptr;
}

int strcmp(const char* s1, const char* s2)
{
    while (*s1 && *s1 == *s2) {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

/* helper to determine if a character is one of the delimiters */
static int is_delim(char c, const char* delim)
{
    while (*delim) {
        if (c == *delim++)
            return 1;
    }
    return 0;
}

char* strtok(char* str, const char* delim)
{
    static char* next;

    if (str)
        next = str;

    if (next == NULL)
        return NULL;

    /* skip leading delimiters */
    while (*next && is_delim(*next, delim))
        next++;

    if (*next == '\0') {
        next = NULL;
        return NULL;
    }

    char* token_start = next;

    /* advance until delimiter or end */
    while (*next && !is_delim(*next, delim))
        next++;

    if (*next) {
        *next = '\0';
        next++;
    } else {
        next = NULL;
    }

    return token_start;
}

char* strdup(char *src)
{
    char *str;
    char *p;
    int len = 0;

    while (src[len])
        len++;
    str = (char *)malloc(len + 1);
    p = str;
    while (*src)
        *p++ = *src++;
    *p = '\0';
    return str;
}

const char* strchr(const char *str, char chr)
{
	if (str == NULL)
		return NULL;

	while (*str)
	{
		if (*str == chr)
			return str;
		str++;
	}

	return NULL;
}

char *strcpy(char *dst, const char *src)
{
	char	*d;
	int		i;

	d = dst;
	i = 0;
	while (*src)
	{
		dst[i] = src[i];
		src++;
		dst++;
	}
	*dst = '\0';
	return (d);

}

int strlen(char *str)
{
	int i;

	i = 0;
	while (str[i])
		i++;

	return (i);
}

int isalpha(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
