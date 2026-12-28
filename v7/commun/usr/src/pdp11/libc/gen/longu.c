/* longueur d'une chaine */
lg(s)
char *s;
{
	int n;

	n = 0;
	while (s[n])
		n++;
	return (n);
}
