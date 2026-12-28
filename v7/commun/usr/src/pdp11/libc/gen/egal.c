/* 1 si les deux chaines sont les memes */
egal(a, b)
char *a, *b;
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return (*a == *b);
}
