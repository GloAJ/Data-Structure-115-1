#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAME_LEN 64
#define MAX_QUEUE 100
#define DEFAULT_CSV "patients.csv"

typedef struct Patient {
    int id;
    char name[NAME_LEN];
    int priority;       /* 1 = Emergency, 2 = Urgent, 3 = Routine */
    int arrival_order;
    int served;
    struct Patient *next;
} Patient;

typedef struct {
    Patient *items[MAX_QUEUE];
    int front;
    int rear;
    int count;
} WaitingQueue;

static Patient *registry_head = NULL;
static int next_patient_id = 1;
static int arrival_counter = 0;

void init_queue(WaitingQueue *q) {
    q->front = 0;
    q->rear = -1;
    q->count = 0;
}

int is_empty(const WaitingQueue *q) {
    return q->count == 0;
}

int is_full(const WaitingQueue *q) {
    return q->count >= MAX_QUEUE;
}

int enqueue(WaitingQueue *q, Patient *p) {
    if (is_full(q)) {
        return 0;
    }
    q->rear = (q->rear + 1) % MAX_QUEUE;
    q->items[q->rear] = p;
    q->count++;
    return 1;
}

Patient *dequeue(WaitingQueue *q) {
    if (is_empty(q)) {
        return NULL;
    }
    Patient *p = q->items[q->front];
    q->front = (q->front + 1) % MAX_QUEUE;
    q->count--;
    return p;
}

/* Linked List: insert new patient record at head */
Patient *add_patient_record(const char *name, int priority) {
    Patient *node = (Patient *)malloc(sizeof(Patient));
    if (!node) {
        return NULL;
    }
    node->id = next_patient_id++;
    strncpy(node->name, name, NAME_LEN - 1);
    node->name[NAME_LEN - 1] = '\0';
    node->priority = priority;
    node->arrival_order = ++arrival_counter;
    node->served = 0;
    node->next = registry_head;
    registry_head = node;
    return node;
}

/* Sorting: insertion sort on circular queue snapshot by priority, then arrival */
void sort_queue_by_priority(WaitingQueue *q) {
    if (q->count <= 1) {
        return;
    }

    Patient *ordered[MAX_QUEUE];
    for (int i = 0; i < q->count; i++) {
        ordered[i] = q->items[(q->front + i) % MAX_QUEUE];
    }

    for (int i = 1; i < q->count; i++) {
        Patient *key = ordered[i];
        int j = i - 1;
        while (j >= 0 &&
               (ordered[j]->priority > key->priority ||
                (ordered[j]->priority == key->priority &&
                 ordered[j]->arrival_order > key->arrival_order))) {
            ordered[j + 1] = ordered[j];
            j--;
        }
        ordered[j + 1] = key;
    }

    q->front = 0;
    q->rear = q->count - 1;
    for (int i = 0; i < q->count; i++) {
        q->items[i] = ordered[i];
    }
}

void free_registry(void) {
    Patient *curr = registry_head;
    while (curr != NULL) {
        Patient *next = curr->next;
        free(curr);
        curr = next;
    }
    registry_head = NULL;
    next_patient_id = 1;
    arrival_counter = 0;
}

/* Replace commas/newlines so CSV columns stay intact */
static void sanitize_csv_field(const char *src, char *dst, size_t dst_size) {
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < dst_size; i++) {
        char c = src[i];
        if (c == ',' || c == '\n' || c == '\r') {
            c = ' ';
        }
        dst[j++] = c;
    }
    dst[j] = '\0';
}

/* Save all linked-list patient records to CSV */
int save_records_csv(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        return 0;
    }

    fprintf(fp, "id,name,priority,arrival_order,served\n");
    for (Patient *curr = registry_head; curr != NULL; curr = curr->next) {
        char safe_name[NAME_LEN];
        sanitize_csv_field(curr->name, safe_name, sizeof(safe_name));
        fprintf(fp, "%d,%s,%d,%d,%d\n",
                curr->id, safe_name, curr->priority,
                curr->arrival_order, curr->served);
    }

    fclose(fp);
    return 1;
}

/* Load CSV records into linked list and rebuild unserved waiting queue */
int load_records_csv(const char *filename, WaitingQueue *q) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        return 0;
    }

    free_registry();
    init_queue(q);

    char line[256];
    int line_no = 0;
    int max_id = 0;
    int max_arrival = 0;

    /* Collect unserved patients first, then enqueue in arrival_order */
    Patient *unserved[MAX_QUEUE];
    int unserved_count = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_no++;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') {
            continue;
        }
        if (line_no == 1 && strncmp(line, "id,name,", 8) == 0) {
            continue; /* Skip header */
        }

        int id = 0, priority = 3, arrival = 0, served = 0;
        char name[NAME_LEN] = {0};

        char *p1 = strchr(line, ',');
        if (!p1) continue;
        *p1 = '\0';
        id = atoi(line);

        char *p2 = strchr(p1 + 1, ',');
        if (!p2) continue;
        *p2 = '\0';
        strncpy(name, p1 + 1, NAME_LEN - 1);
        name[NAME_LEN - 1] = '\0';

        if (sscanf(p2 + 1, "%d,%d,%d", &priority, &arrival, &served) != 3) {
            continue;
        }

        Patient *node = (Patient *)malloc(sizeof(Patient));
        if (!node) {
            fclose(fp);
            return 0;
        }
        node->id = id;
        strcpy(node->name, name);
        node->priority = priority;
        node->arrival_order = arrival;
        node->served = served;
        node->next = registry_head;
        registry_head = node;

        if (id > max_id) max_id = id;
        if (arrival > max_arrival) max_arrival = arrival;

        if (!served && unserved_count < MAX_QUEUE) {
            unserved[unserved_count++] = node;
        }
    }

    fclose(fp);

    /* Sort unserved by arrival_order so FIFO queue matches original order */
    for (int i = 1; i < unserved_count; i++) {
        Patient *key = unserved[i];
        int j = i - 1;
        while (j >= 0 && unserved[j]->arrival_order > key->arrival_order) {
            unserved[j + 1] = unserved[j];
            j--;
        }
        unserved[j + 1] = key;
    }

    for (int i = 0; i < unserved_count; i++) {
        enqueue(q, unserved[i]);
    }

    next_patient_id = max_id + 1;
    arrival_counter = max_arrival;
    return 1;
}

void print_waiting_queue(const WaitingQueue *q) {
    if (is_empty(q)) {
        printf("Waiting room is currently empty.\n");
        return;
    }
    printf("\n--- Active Waiting Queue (%d) ---\n", q->count);
    for (int i = 0; i < q->count; i++) {
        Patient *p = q->items[(q->front + i) % MAX_QUEUE];
        printf("%d. [ID %d] %s | Priority: %d | Arrived: #%d\n",
               i + 1, p->id, p->name, p->priority, p->arrival_order);
    }
}

void print_all_records(void) {
    if (!registry_head) {
        printf("No patient records found.\n");
        return;
    }
    printf("\n--- Patient Registry (Linked List) ---\n");
    for (Patient *curr = registry_head; curr != NULL; curr = curr->next) {
        printf("ID %d | %s | Priority: %d | Arrived: #%d | Status: %s\n",
               curr->id, curr->name, curr->priority, curr->arrival_order,
               curr->served ? "Served" : "Waiting");
    }
}

static void clear_stdin(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

/* Basic unit tests for queue, sorting, and CSV round-trip */
void run_tests(void) {
    WaitingQueue q;
    init_queue(&q);
    free_registry();

    Patient *p1 = add_patient_record("Alice", 3);
    Patient *p2 = add_patient_record("Bob", 1);
    Patient *p3 = add_patient_record("Cara", 1);
    enqueue(&q, p1);
    enqueue(&q, p2);
    enqueue(&q, p3);

    /* Priority sort: Bob (1, #2) -> Cara (1, #3) -> Alice (3, #1) */
    sort_queue_by_priority(&q);
    Patient *first = dequeue(&q);
    Patient *second = dequeue(&q);
    assert(first == p2);
    assert(second == p3);
    first->served = 1;

    /* CSV save/load round-trip */
    const char *test_file = "test_patients.csv";
    assert(save_records_csv(test_file) == 1);

    WaitingQueue loaded_q;
    assert(load_records_csv(test_file, &loaded_q) == 1);
    assert(loaded_q.count == 2); /* Cara and Alice still waiting */
    assert(next_patient_id == 4);
    assert(arrival_counter == 3);

    Patient *rem1 = dequeue(&loaded_q);
    Patient *rem2 = dequeue(&loaded_q);
    assert(strcmp(rem1->name, "Alice") == 0);
    assert(strcmp(rem2->name, "Cara") == 0);

    free_registry();
    remove(test_file);
    printf("All tests passed.\n");
}

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "--test") == 0) {
        run_tests();
        return 0;
    }

    WaitingQueue queue;
    init_queue(&queue);

    int choice = 0;
    while (1) {
        printf("\n=== Clinic Registration System ===\n");
        printf("1. Register patient\n");
        printf("2. Call next patient\n");
        printf("3. Sort waiting queue by priority\n");
        printf("4. View waiting queue\n");
        printf("5. View all patient records\n");
        printf("6. Save records to CSV (%s)\n", DEFAULT_CSV);
        printf("7. Load records from CSV (%s)\n", DEFAULT_CSV);
        printf("0. Exit\n");
        printf("Select: ");

        if (scanf("%d", &choice) != 1) {
            clear_stdin();
            printf("Invalid input.\n");
            continue;
        }
        clear_stdin();

        if (choice == 0) {
            break;
        } else if (choice == 1) {
            char name[NAME_LEN];
            int priority = 3;

            printf("Patient name: ");
            if (!fgets(name, NAME_LEN, stdin)) {
                continue;
            }
            name[strcspn(name, "\n")] = '\0';

            printf("Priority (1=Emergency, 2=Urgent, 3=Routine): ");
            if (scanf("%d", &priority) != 1 || priority < 1 || priority > 3) {
                clear_stdin();
                printf("Invalid priority; defaulting to 3.\n");
                priority = 3;
            } else {
                clear_stdin();
            }

            Patient *p = add_patient_record(name, priority);
            if (!p || !enqueue(&queue, p)) {
                printf("Failed to register patient.\n");
            } else {
                printf("Registered %s (ID %d).\n", p->name, p->id);
            }
        } else if (choice == 2) {
            Patient *next_p = dequeue(&queue);
            if (!next_p) {
                printf("No patients waiting.\n");
            } else {
                next_p->served = 1;
                printf("Calling patient: %s (ID %d, Priority %d)\n",
                       next_p->name, next_p->id, next_p->priority);
            }
        } else if (choice == 3) {
            sort_queue_by_priority(&queue);
            printf("Waiting queue sorted by priority.\n");
        } else if (choice == 4) {
            print_waiting_queue(&queue);
        } else if (choice == 5) {
            print_all_records();
        } else if (choice == 6) {
            if (save_records_csv(DEFAULT_CSV)) {
                printf("Saved records to %s.\n", DEFAULT_CSV);
            } else {
                printf("Failed to save %s.\n", DEFAULT_CSV);
            }
        } else if (choice == 7) {
            if (load_records_csv(DEFAULT_CSV, &queue)) {
                printf("Loaded records from %s.\n", DEFAULT_CSV);
            } else {
                printf("Failed to load %s.\n", DEFAULT_CSV);
            }
        } else {
            printf("Unknown option.\n");
        }
    }

    free_registry();
    return 0;
}
