inconnu(qui, o)
char *qui, *o;
{
	ecrire(2, qui);
	ecrire(2, ": option inconnue '");
	ecrire(2, o);
	ecrire(2, "'\n");
	exit(2);
}
