#include <stdio.h>
#include <time.h>
#include <Windows.h>
#include <limits.h>

int task1() {
	printf("Задание 1\n");
	int a, b;
	if (scanf("%d %d", &a, &b) != 2) {
		return 1;
	}

	int* p_a = &a;
	int* p_b = &b;

	if (a > b) {
		*p_a *= 2;
	}
	else {
		*p_b /= 2;
	}

	return 0;
}

int task2() {
	printf("Задание 2\n");
	int ret = 0;
	double* a = NULL, * b = NULL;
	a = calloc(1, sizeof(double));
	if (a == NULL) {
		goto error_2;
	}

	b = calloc(1, sizeof(double));

	if (b == NULL) {
		goto error_2;
	}

	if (scanf("%lf %lf", a, b) != 2) {
		goto error_2;
	}

	*a *= 2;
	goto exit_2;

error_2:
	ret = 1;
exit_2:
	free(a);
	free(b);
	return ret;
}

int task3() {
	printf("Задание 3\n");
	int n = rand() % 100 + 2;
	int m = rand() % 100 + 2;
	int* x = NULL, *y = NULL;
	int ret = 0;

	x = calloc(n, sizeof(int));
	if (x == NULL) {
		goto error_3;
	}

	for (int i = 0; i < n; ++i) {
		x[i] = rand() % 10;
	}

	y = calloc(m, sizeof(int));
	if (y == NULL) {
		goto error_3;
	}

	for (int i = 0; i < m; ++i) {
		y[i] = rand() % 10;
	}

	int cnt = 0;
	for (int i = 0; i < m; ++i) {
		if (y[i] == x[1]) {
			++cnt;
		}
	}

	printf("%d\n", cnt);
	goto exit_3;

error_3:
	ret = 1;
exit_3:
	free(x);
	free(y);
	return ret;
}

static inline void swap(int* a, int* b) {
	int tmp = *a;
	*a = *b;
	*b = tmp;
}

static void select_sort(int* arr, int size) {
	if (arr == NULL || size == 0) {
		return;
	}

	int idx = 0;
	for (int i = 0; i < size - 1; ++i) {
		int m = i;
		for (int j = i + 1; j < size; ++j) {
			if (arr[j] < arr[m]) {
				m = j;
			}
		}

		swap(arr + i, arr + m);
	}
}

int task4() {
	printf("Задание 4\n");
	int* a = NULL, * b = NULL, n = rand() % 100;
	int ret = 0;

	a = calloc(n, sizeof(int));
	if (a == NULL) {
		goto error_4;
	}
	for (int i = 0; i < n; ++i) {
		a[i] = rand() % 201 - 100;
	}

	b = calloc(n, sizeof(int));
	if (b == NULL) {
		goto error_4;
	}

	int cnt = 0;
	for (int i = 0; i < n; ++i) {
		if (a[i] > 0) {
			b[cnt++] = 3 * a[i];
		}
	}

	int* tmp = realloc(b, sizeof(int) * cnt);
	if (tmp == NULL) {
		goto error_4;
	}
	b = tmp;

	select_sort(b, cnt);
	goto exit_4;

error_4:
	ret = 1;
exit_4:
	free(a);
	free(b);
	return ret;
}

int task5_intrnl(int *m_time, int *s_time) {
	if (m_time == NULL) {
		return 1;
	}

	*s_time = *m_time * 60;
	return 0;
}

int task5() {
	printf("Задание 5\n");
	int test1[2] = { 60, 0 };
	int test2[2] = { 50, 0 };

	if (task5_intrnl(test1, test1 + 1)) {
		return 1;
	}
	if (task5_intrnl(test2, test2 + 1)) {
		return 1;
	}

	printf("Тест 1:\t%dm -> %ds\n", test1[0], test1[1]);
	printf("Тест 2:\t%dm -> %ds\n", test2[0], test2[1]);

	return 0;
}

typedef struct addr_t {
	char *street_name;
	int house;
	int flat;
} addr_t;

typedef struct survey_t {
	char *surname;
	char *city_name;
	addr_t addr;
} survey_t;

static char* generate_rand_str(int n) {
	char* array = calloc(n + 1, sizeof(char));
	if (array == NULL) {
		return NULL;
	}

	for (int i = 0; i < n; ++i) {
		array[i] = 48 + rand() % (90 - 48 + 1);
	}

	return array;
}

static survey_t* generate_surveys(int n) {
	survey_t* surveys = calloc(n, sizeof(survey_t));
	if (surveys == NULL) {
		return NULL;
	}

	for (int i = 0; i < n; ++i) {
		surveys[i].city_name = generate_rand_str(5);
		if (surveys[i].city_name == NULL) {
			return NULL;
		}

		surveys[i].surname = generate_rand_str(16);
		if (surveys[i].surname == NULL) {
			return NULL;
		}

		surveys[i].addr.street_name = generate_rand_str(5);
		if (surveys[i].surname == NULL) {
			return NULL;
		}

		surveys[i].addr.flat = rand() % 10;
		surveys[i].addr.house = rand() % 20;
	}

	return surveys;
}

static void delete_surveys(survey_t* surveys, int n) {
	if (surveys == NULL) {
		return;
	}

	for (int i = 0; i < n; ++i) {
		free(surveys[i].addr.street_name);
		free(surveys[i].surname);
		free(surveys[i].city_name);
	}

	free(surveys);
}

static inline int compare_addr(addr_t* a, addr_t* b) {
	return !strcmp(a->street_name, b->street_name) && a->flat == b->flat && a->house == b->house;
}

static void print_survey(survey_t* survey) {
	if (survey == NULL) {
		return;
	}

	if (survey->addr.street_name == NULL || survey->city_name == NULL || survey->surname == NULL) {
		return;
	}

	printf("Фамилия:\t%s\nГород\t%s\nАдрес:\tул. %s, д. %d, кв. %d\n",
		survey->surname,
		survey->city_name,
		survey->addr.street_name,
		survey->addr.house,
		survey->addr.flat
	);
}

int task6() {
	printf("Задание 6\n");
	survey_t* surveys = generate_surveys(100);
	if (surveys == NULL) {
		delete_surveys(surveys, 100);
		return 1;
	}

	survey_t* ptr_a = NULL, *ptr_b = NULL;
	int found = 0;
	for (int i = 0; i < 100; ++i) {
		ptr_a = surveys + i;
		for (int j = 0; j < 0; ++j) {
			ptr_b = surveys + j;
			if (ptr_a == ptr_b) {
				continue;
			}

			if (strcmp(ptr_a->city_name, ptr_b->city_name) && compare_addr(&ptr_a->addr, &ptr_b->addr)) {
				found = 1;
				break;
			}
		}

		if (found) {
			break;
		}
	}

	if (found) {
		printf("%s\n", "Житель 1");
		print_survey(ptr_a);
		printf("%s\n", "Житель 2");
		print_survey(ptr_b);
	}
	else {
		printf("%s\n", "Таких жителей не найдено");
	}

	delete_surveys(surveys, 100);
	return 0;
}

typedef struct flight_schedule_t {
	char* destination;
	time_t departure;
	time_t arrival;
	time_t flight_duration;
} flight_schedule_t;

static void delete_schedule(flight_schedule_t *schedules, int n) {
	if (schedules == NULL) {
		return;
	}


	for (int i = 0; i < n; ++i) {
		free(schedules[i].destination);
	}

	free(schedules);
}

static flight_schedule_t* create_schedule(int n) {
	if (n <= 0) {
		return NULL;
	}

	flight_schedule_t* arr = calloc(n, sizeof(flight_schedule_t));
	if (arr == NULL) {
		return NULL;
	}

	for (int i = 0; i < n; ++i) {
		arr[i].destination = generate_rand_str(6);
		if (arr[i].destination == NULL) {
			return NULL;
		}

		arr[i].departure = rand() % ((__int64)INT_MAX - (__int64)INT_MIN + 1) + INT_MIN;
		arr[i].arrival = rand() % ((__int64)INT_MAX - (__int64)INT_MIN + 1) + INT_MIN + arr[i].departure;
		arr[i].flight_duration = abs(arr[i].arrival - arr[i].departure);
	}

	return arr;
}

static void print_schedule(flight_schedule_t* schedule) {
	if (schedule == NULL) {
		return;
	}

	if (schedule->destination == NULL) {
		return;
	}

	char buf1[128] = { 0 };
	char buf2[128] = { 0 };

	strftime(buf1, 128, "%Y-%m-%d %H:%M:%S", schedule->departure);
	strftime(buf2, 128, "%Y-%m-%d %H:%M:%S", schedule->arrival);

	printf("Точка назначения:\t%s\nВылет:\t%s\nПрилёт:\t%s\nВремя полёта:\t%lld часов\n",
		schedule->destination,
		buf1,
		buf2,
		(schedule->arrival - schedule->departure) / 3600
	);
}

typedef int(__cdecl* compar_t)(const void*, const void*);

static inline int schedule_compare(flight_schedule_t* a, flight_schedule_t* b) {
	return strcmp(a->destination, b->destination);
}

int task7() {
	printf("Задание 7\n");
	flight_schedule_t* schedules = create_schedule(10);
	if (schedules == NULL) {
		delete_schedule(schedules, 10);
		return 1;
	}

	flight_schedule_t* new_schedules = create_schedule(10);
	if (new_schedules == NULL) {
		delete_schedule(schedules, 10);
		delete_schedule(new_schedules, 10);
		return 1;
	}

	int new_size = 0;
	for (int i = 0; i < 10; ++i) {
		int a_cnt = 0;
		char* dst_ptr = schedules[i].destination;
		while (*dst_ptr) {
			if (*dst_ptr++ == 'a' || *dst_ptr++ == 'A') {
				++a_cnt;
			}
		}

		if (a_cnt == 2) {
			memcpy(new_schedules + new_size++, schedules + i, sizeof(flight_schedule_t));
		}
	}

	if (new_size == 0) {
		printf("Ничего не найдено =(\n");
		delete_schedule(schedules, 10);
		delete_schedule(new_schedules, 10);
		return 0;
	}

	flight_schedule_t* tmp = realloc(new_schedules, sizeof(flight_schedule_t) * new_size);
	if (tmp == NULL) {
		delete_schedule(schedules, 10);
		delete_schedule(new_schedules, 10);
		return 1;
	}

	new_schedules = tmp;
	qsort(new_schedules, new_size, sizeof(flight_schedule_t), (compar_t)schedule_compare);

	for (int i = 0; i < new_size; ++i) {
		print_schedule(new_schedules + i);
	}

	delete_schedule(schedules, 10);
	delete_schedule(new_schedules, new_size);
	return 0;
}

int wmain(int argc, WCHAR** argv) {
	system("chcp 1251");
	if (   task1()
		|| task2()
		|| task3()
		|| task4()
		|| task5()
		|| task6()
		|| task7()
	) {
		return 1;
	}

	return 0;
}