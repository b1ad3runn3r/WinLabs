#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <math.h>
#include <locale.h>
#include <stdlib.h>
#include <windows.h>

#define CMP_AND_ASSIGN(x) \
	if (x < 0 && (-x) % 2 == 1 && x < target) { \
		target = x; \
	}

int task1() {
	printf("Задание 1\n");
	char buf[256 + 1] = { 0 };
	if (gets_s(buf, 256) == NULL) {
		return 1;
	}
	
	printf("'%c'; 'Меня зовут '%s'; %d, %d; %lf, %lf; %d.\n", 'A', buf, 789, -76, 956.361, -395.659, 794);
	return 0;
}

int task2() {
	printf("Задание 2\n");
	int a, b, c, d;
	if (scanf("%d %d %d %d", &a, &b, &c, &d) != 4) {
		return 1;
	}

	int target = INT_MAX;

	CMP_AND_ASSIGN(a);
	CMP_AND_ASSIGN(b);
	CMP_AND_ASSIGN(c);
	CMP_AND_ASSIGN(d);

	if (target == INT_MAX) {
		printf("Нет нужного числа =(\n");
	}
	else {
		printf("%d\n", target);
	}
	
	return 0;
}

int task3() {
	printf("Задание 3\n");
	int A[10] = { 1, 10, 4, -6, -129120, -72891, -100000, 819, 11111, -7777777 };
	for (int i = 0; i < 10; ++i) {
		if (A[i] % 10 == 0) {
			printf("%d\n", A[i]);
		}
	}

	int M[10][10] = { 0 };

	printf("Матрица: \n");
	for (int i = 0; i < 10; ++i) {
		for (int j = 0; j < 10; ++j) {
			M[i][j] = rand() % (100 - (-100) + 1) + (-100);
			printf("%d, ", M[i][j]);
		}
		printf("\n");
	}

	for (int j = 0; j < 10; ++j) {
		double mean = 0;
		for (int i = 0; i < 10; ++i) {
			mean += (double)M[i][j];
		}

		printf("%lf\n", mean / 10.0);
	}

	return 0;
}

typedef struct fraction {
	unsigned int nom;
	unsigned int denom;
} fraction;

int task4() {
	printf("Задание 4\n");
	fraction ai_2 = { 1, 1 }, ai_1 = { 2, 1 };
	fraction ai;

	ai.nom = ai_1.nom + ai_2.nom;
	ai.denom = ai_1.denom + ai_2.denom;

	// a/b - c/d = (a * d - b * c) / (b * d)
	double delta = ((double)(ai.nom * ai_1.denom) - (double)(ai.denom * ai_1.nom)) / (ai.denom * ai_1.denom);
	while (fabs(delta) >= 0.001) {
		ai_2 = ai_1;
		ai_1 = ai;

		ai.nom = ai_1.nom + ai_2.nom;
		ai.denom = ai_1.denom + ai_2.denom;

		// a/b - c/d = (a * d - b * c) / (b * d)
		delta = ((double)(ai.nom * ai_1.denom) - (double)(ai.denom * ai_1.nom)) / (ai.denom * ai_1.denom);
	}
	
	printf("%u/%u\n", ai.nom, ai.denom);
	return 0;
}

int task5() {
	printf("Задание 5\n");
	char buf[256 + 1];

	int c;
	while ((c = getchar()) != '\n' && c != EOF) {}

	if (gets_s(buf, 256) == NULL) {
		return 1;
	}
	
	char* word = strtok(buf, " ");
	while (word != NULL) {
		if (word[strlen(word) - 1] == 'r') {
			printf("%s\n", word);
		}
		word = strtok(NULL, " ");
	}

	return 0;
 }

int main() {

	//SetConsoleOutputCP(1251);
	//SetConsoleCP(1251);

	//setlocale(LC_ALL, "Rus");
	//setlocale(LC_NUMERIC, "C");
	system("chcp 1251");

	if (   task1()
		|| task2()
		|| task3()
		|| task4()
		|| task5()
	) {
		return 1;
	}


	return 0;
}