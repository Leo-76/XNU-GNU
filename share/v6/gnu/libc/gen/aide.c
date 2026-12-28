/* a la facon GNU : --help et --version */
aide(qui, a, forme)
char *qui, *a, *forme;
{
	if (egal(a, "--help")) {
		ecrire(1, "Usage: ");
		ecrire(1, forme);
		ecrire(1, "\n");
		exit(0);
	}
	if (egal(a, "--version")) {
		ecrire(1, qui);
		ecrire(1, " : programme de ce projet au style GNU (pas un outil GNU)\n");
		exit(0);
	}
}
