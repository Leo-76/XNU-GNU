/* ecrit une chaine sur un descripteur */
ecrire(f, s)
int f;
char *s;
{
	write(f, s, lg(s));
}
