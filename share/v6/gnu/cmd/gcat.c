/* cat au style GNU : -n ou --number */
int num, ligne, debut;

copie(f)
int f;
{
	char b[512];
	int n, i;

	while ((n = read(f, b, 512)) > 0) {
		if (num == 0) {
			write(1, b, n);
			continue;
		}
		for (i = 0; i < n; i++) {
			if (debut) {
				nombre(ligne++, 6);
				ecrire(1, "	");
			}
			write(1, &b[i], 1);
			debut = b[i] == '\n';
		}
	}
}

main(argc, argv)
int argc;
char **argv;
{
	int i, f;

	ligne = 1;
	debut = 1;
	i = 1;
	while (i < argc && argv[i][0] == '-') {
		aide("gcat", argv[i], "gcat [-n|--number] [FICHIER]...");
		if (!egal(argv[i], "-n") && !egal(argv[i], "--number"))
			inconnu("gcat", argv[i]);
		num = 1;
		i++;
	}
	if (i == argc)
		copie(0);
	for (; i < argc; i++) {
		if ((f = open(argv[i], 0)) < 0) {
			ecrire(2, "gcat: ");
			ecrire(2, argv[i]);
			ecrire(2, ": introuvable\n");
			continue;
		}
		copie(f);
		close(f);
	}
	exit(0);
}
