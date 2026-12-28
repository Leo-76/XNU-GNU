/* a la facon BSD : « illegal option » puis « usage: » */
usage(qui, o, forme)
char *qui, *o, *forme;
{
	ecrire(2, qui);
	ecrire(2, ": illegal option -- ");
	ecrire(2, o + 1);
	ecrire(2, "\nusage: ");
	ecrire(2, forme);
	ecrire(2, "\n");
	exit(1);
}
