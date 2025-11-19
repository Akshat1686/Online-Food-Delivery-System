#ifndef FOOD_DEL_H
#define FOOD_DEL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_NAME 64
#define MAX_USERS 100
#define MAX_ORDERS 500
#define TAX_PERCENT 5.0
#define DEFAULT_MAX_MENU_ITEMS 30
#define DEFAULT_TAX_PERCENT 5.0

typedef enum { REGULAR = 1, PREMIUM = 2 } CustomerType;

typedef struct {
    int id;
    char name[MAX_NAME];
    double price;
} MenuItem;

typedef struct Restaurant {
    int id;
    char name[MAX_NAME];
    double avg_rating;
    int rating_count;
    MenuItem *menu;
    int menu_count;
    int max_menu_items;
    struct Restaurant *next;
} Restaurant;

typedef struct {
    int id;
    char name[MAX_NAME];
    char type[16];
    char gender[10];
    char phone[24];
} User;

typedef struct {
    int orderId;
    char customerName[MAX_NAME];
    int restaurantId;
    CustomerType ctype;
    double billAmount;
    int statusIndex; /* 0:Placed,1:Preparing,2:Out for Delivery,3:Delivered */
    char status[32];
    long seq; /* sequence to break ties */
} Order;

/* BST for ratings (used only for display) */
typedef struct RatingNode {
    int id;
    char name[MAX_NAME];
    double rating;
    struct RatingNode *left, *right;
} RatingNode;

/* Priority Queue (max-heap) for pending orders */
typedef struct {
    Order **arr;
    int size;
    int capacity;
} OrderPQ;

/* User Visit Tracking using BST */
typedef struct VisitNode {
    char userName[MAX_NAME];
    char gender[10];
    char type[10];
    char restaurantName[MAX_NAME];
    int visitCount;
    struct VisitNode *left, *right;
} VisitNode;

/* Global variable declarations */
extern int global_max_menu_items;
extern double global_tax_percent;
extern Restaurant *restaurant_head;
extern User users[];
extern int userCount;
extern Order orders[];
extern int orderCount;
extern int nextOrderId;
extern long globalSeq;
extern const char *status_states[];
extern RatingNode *rating_root;
extern OrderPQ *orderPQ;
extern VisitNode *visit_root;

/* Utility functions */
void *xmalloc(size_t s);
int str_ieq(const char *a, const char *b);

/* File loaders/savers */
void ensure_orders_file_exists(void);
void load_users(void);
void load_restaurants(void);
void load_menu(void);
void save_restaurants_to_csv(void);
void save_orders_to_csv(void);
void load_orders_from_csv(void);

/* Rating BST functions */
RatingNode *insert_rating_node(RatingNode *root, int id, char *name, double rating);
void rebuild_rating_tree(void);
void show_top_rated(RatingNode *root);

/* Priority Queue functions */
OrderPQ *create_order_pq(int cap);
int order_cmp(Order *a, Order *b);
void swap_ordptr(Order **a, Order **b);
void heapify_up(OrderPQ *pq, int idx);
void heapify_down(OrderPQ *pq, int idx);
void pq_insert(OrderPQ *pq, Order *o);
Order *pq_extract_max(OrderPQ *pq);

/* User/Interaction functions */
int login_user(char *nameOut, CustomerType *ctypeOut);
void register_user(void);

/* Order & Billing functions */
void compute_bill_for_order(Order *o, Restaurant *r);
void add_order_to_system(Order *o, OrderPQ *pq);
void load_pending_orders_into_pq(OrderPQ *pq);
void process_next_order(OrderPQ *pq);

/* Display functions */
void show_restaurants(void);
void show_menu_for_rest(int restId);
void show_all_orders(void);

/* Cancel Order functions */
void remove_from_pq(OrderPQ *pq, int orderId);
void cancel_order(OrderPQ *pq);

/* Visit Tracking functions */
void record_visit(char *userName, char *gender, char *type, char *restaurantName);
VisitNode *insert_visit(VisitNode *root, char *userName, char *gender, char *type, char *restaurantName);
VisitNode *find_visit(VisitNode *root, char *userName, char *restaurantName);
void save_visits_to_csv(VisitNode *root, FILE *fp);
void load_visits_from_csv(void);
void display_visits_inorder(VisitNode *root);

/* Order ID functions */
int load_last_order_id(void);
void save_last_order_id(int id);

#endif /* FOOD_DEL_H */

