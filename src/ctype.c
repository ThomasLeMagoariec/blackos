#include "ctype.h"

int isupper(int c)
{
	return (c >= 'A' && c <= 'Z');
}
int islower(int c)
{
	return (c >= 'a' && c <= 'z');
}

int toupper(int c)
{
	return islower(c) ? c - 32 : c;
}

int tolower(int c)
{
	return isupper(c) ? c + 32 : c;
}
