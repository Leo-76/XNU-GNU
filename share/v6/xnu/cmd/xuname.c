/* uname a la BSD : V6 et V7 n'ont pas cet appel, les noms sont fixes */
main(argc, argv)
int argc;
char **argv;
{
	if (argc > 1 && !egal(argv[1], "-a"))
		usage("xuname", argv[1], "xuname [-a]");
	if (argc > 1)
		ecrire(1, "UNIX pdp11 (commandes au style XNU)\n");
	else
		ecrire(1, "UNIX\n");
	exit(0);
}
