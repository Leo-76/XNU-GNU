/* uname au style GNU */
main(argc, argv)
int argc;
char **argv;
{
	if (argc > 1) {
		aide("guname", argv[1], "guname [-a|--all]");
		if (!egal(argv[1], "-a") && !egal(argv[1], "--all"))
			inconnu("guname", argv[1]);
		ecrire(1, "UNIX pdp11 (commandes au style GNU)\n");
	} else
		ecrire(1, "UNIX\n");
	exit(0);
}
