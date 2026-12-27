/* wc au style GNU */
main(argc, argv)
int argc;
char **argv;
{
	char b[512];
	int f, n, i, l, m, c, dans;

	f = 0;
	l = 0;
	m = 0;
	c = 0;
	dans = 0;
	if (argc > 1)
		aide("gwc", argv[1], "gwc [FICHIER]");
	if (argc > 1 && (f = open(argv[1], 0)) < 0) {
		ecrire(2, "wc: fichier introuvable\n");
		exit(1);
	}
	while ((n = read(f, b, 512)) > 0)
		for (i = 0; i < n; i++) {
			c++;
			if (b[i] == '\n')
				l++;
			if (b[i] == ' ' || b[i] == '\n' || b[i] == '	')
				dans = 0;
			else if (dans == 0) {
				dans = 1;
				m++;
			}
		}
	nombre(l, 0);
	ecrire(1, " ");
	nombre(m, 0);
	ecrire(1, " ");
	nombre(c, 0);
	if (argc > 1) {
		ecrire(1, " ");
		ecrire(1, argv[1]);
	}
	ecrire(1, "\n");
	exit(0);
}
