#pragma once
#include <stdbool.h>
#include <stdint.h>

struct node {
	unsigned int id;
	struct node *next;
};

struct linked_list {
	struct node *head;
};

struct linked_list *list_create(void);
void list_add(struct linked_list *list, unsigned int id);
bool list_contains(const struct linked_list *list, unsigned int id);
bool list_remove(struct linked_list *list, unsigned int id);
void list_remove_all(struct linked_list *list);
void list_free(struct linked_list *list);