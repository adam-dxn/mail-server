#include "linkedlist.h"
#include <stdlib.h>

struct linked_list * list_create()
{
	struct linked_list *list = malloc(sizeof(struct linked_list));
	if (!list)
		return NULL;
	list->head = NULL;
	return list;
}

void list_add(struct linked_list *list, unsigned int id)
{
	struct node *n, *cur;

	n = (struct node *) malloc(sizeof(struct node));
	if (!n)
		return;
	n->id = id;
	n->next = NULL;
	if (!list->head) { /* Adding the first node */
		list->head = n;
		return;
	}
	cur = list->head;
	while (cur->next)
		cur = cur->next;
	cur->next = n;
}

bool list_contains(const struct linked_list *list, unsigned int id) {
	struct node *cur;

	if (!list)
		return false;
	cur = list->head;
	while (cur) {
		if (cur->id == id)
			return true;
		cur = cur->next;
	}
	return false;
}

bool list_remove(struct linked_list *list, unsigned int id) {
	struct node *cur;
	struct node *prev;

	if (!list)
		return false;

	cur = list->head;
	prev = NULL;

	while (cur) {
		if (cur->id == id) {
			if (prev)
				prev->next = cur->next;
			else
				list->head = cur->next;
			free(cur);
			return true;
		}
		prev = cur;
		cur = cur->next;
	}
	return false;
}

void list_remove_all(struct linked_list *list)
{
	struct node *cur, *tmp;

	if (!list)
		return;

	cur = list->head;
	while (cur) {
		tmp = cur;
		cur = cur->next;
		free(tmp);
	}
	list->head = NULL;
}

void list_free(struct linked_list *list)
{
	list_remove_all(list);
	free(list);
}