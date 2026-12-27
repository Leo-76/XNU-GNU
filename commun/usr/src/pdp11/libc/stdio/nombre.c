/* ecrit un entier positif cadre a droite sur la largeur demandee */
nombre(n, larg)
int n, larg;
{
	char t[16];
	int i;

	i = 15;
	t[15] = 0;
	do {
		t[--i] = '0' + n % 10;
		n = n / 10;
	} while (n);
	while (15 - i < larg)
		t[--i] = ' ';
	ecrire(1, &t[i]);
}
