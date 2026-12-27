/* echo au style GNU : -n, --help, --version */
main(argc, argv)
int argc;
char **argv;
{
	int i, n;

	i = 1;
	n = 0;
	if (argc > 1) {
		aide("gecho", argv[1], "gecho [-n] [TEXTE]...");
		if (egal(argv[1], "-n")) {
			n = 1;
			i = 2;
		}
	}
	while (i < argc) {
		ecrire(1, argv[i]);
		if (++i < argc)
			ecrire(1, " ");
	}
	if (n == 0)
		ecrire(1, "\n");
	exit(0);
}
