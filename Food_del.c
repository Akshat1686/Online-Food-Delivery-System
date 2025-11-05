
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_NAME 64
#define MAX_MENU_ITEMS 30
#define MAX_USERS 100
#define MAX_ORDERS 500
#define TAX_PERCENT 5.0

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
    MenuItem menu[MAX_MENU_ITEMS];
    int menu_count;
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

/* Globals */
Restaurant *restaurant_head = NULL;
User users[MAX_USERS];
int userCount = 0;

Order orders[MAX_ORDERS];
int orderCount = 0;
int nextOrderId = 0;
long globalSeq = 0;

const char *status_states[] = {"Placed","Preparing","Out for Delivery","Delivered","Cancelled"};

RatingNode *rating_root = NULL;

/* Priority Queue (max-heap) for pending orders */
typedef struct {
    Order **arr;
    int size;
    int capacity;
} OrderPQ;

OrderPQ *orderPQ = NULL;

/* ---------- USER VISIT TRACKING USING BST ---------- */

typedef struct VisitNode {
    char userName[MAX_NAME];
    char gender[10];
    char type[10];
    char restaurantName[MAX_NAME];
    int visitCount;
    struct VisitNode *left, *right;
} VisitNode;

VisitNode *visit_root = NULL;

/* --- Function Prototypes for Visits --- */
void record_visit(char *userName, char *gender, char *type, char *restaurantName);
VisitNode *insert_visit(VisitNode *root, char *userName, char *gender, char *type, char *restaurantName);
VisitNode *find_visit(VisitNode *root, char *userName, char *restaurantName);
void save_visits_to_csv(VisitNode *root, FILE *fp);
void load_visits_from_csv();
void display_visits_inorder(VisitNode *root);


/* ---------- Utility ---------- */
void *xmalloc(size_t s){ void *p = malloc(s); if(!p){ printf("Memory error\n"); exit(1);} return p; }
int str_ieq(const char *a,const char *b){ return strcasecmp(a,b)==0; }

/* ---------- File loaders/savers ---------- */
void ensure_orders_file_exists(){
    FILE *f = fopen("orders.csv","r");
    if(!f){
        f = fopen("orders.csv","w");
        if(f){
            fprintf(f,"OrderID,CustomerName,RestaurantID,CustomerType,BillAmount,Status\n");
            fclose(f);
        }
    } else fclose(f);
}

void load_users(){
    FILE *fp = fopen("users.csv","r");
    if(!fp) return;
    char line[256];
    if(!fgets(line,sizeof(line),fp)){ fclose(fp); return; } /* skip header */
    while(fgets(line,sizeof(line),fp)){
        if(userCount >= MAX_USERS) break;
    sscanf(line, "%d,%[^,],%[^,],%[^,],%s",
       &users[userCount].id, users[userCount].name,
       users[userCount].type, users[userCount].gender, users[userCount].phone);
        userCount++;
    }
    fclose(fp);
}

void load_restaurants(){
    FILE *fp = fopen("restaurants.csv","r");
    if(!fp) return;
    char line[512];
    if(!fgets(line,sizeof(line),fp)){ fclose(fp); return; } /* skip header if exists */
    /* detect header by checking if line contains non-digit start */
    if(strchr(line,',') && (line[0]<'0' || line[0]>'9')) {
        /* header consumed, continue reading */
    } else {
        /* line is first data row, process it */
        /* push file pointer back by processing this line */
        /* we'll handle by processing the first line below before loop */
        /* but simpler: use rewind and skip header robustly */
        rewind(fp);
        fgets(line,sizeof(line),fp); /* skip header */
    }
    while(fgets(line,sizeof(line),fp)){
        if(orderCount >= MAX_ORDERS) break; /* irrelevant */
        Restaurant *r = xmalloc(sizeof(Restaurant));
        r->menu_count = 0;
        r->next = restaurant_head;
        /* expected CSV: ID,Name,AverageRating,RatingCount  OR RestaurantID,Name,Zone,AverageRating,RatingCount
           We support both by scanning flexible number of fields.
        */
        int id; double avg; int rc;
        char name[MAX_NAME];
        /* try two formats */
        if(sscanf(line,"%d,%[^,],%lf,%d",&id,name,&avg,&rc) == 4){
            r->id = id;
            strncpy(r->name,name,MAX_NAME-1);
            r->avg_rating = avg;
            r->rating_count = rc;
        } else {
            /* fallback: try 5 field with zone */
            int zone;
            if(sscanf(line,"%d,%[^,],%d,%lf,%d",&id,name,&zone,&avg,&rc) == 5){
                r->id = id;
                strncpy(r->name,name,MAX_NAME-1);
                r->avg_rating = avg;
                r->rating_count = rc;
            } else {
                free(r);
                continue;
            }
        }
        restaurant_head = r;
    }
    fclose(fp);
}

void load_menu(){
    FILE *fp = fopen("menu.csv","r");
    if(!fp) return;
    char line[256];
    if(!fgets(line,sizeof(line),fp)){ fclose(fp); return; } /* skip header */
    while(fgets(line,sizeof(line),fp)){
        int restId,itemId; char itemName[MAX_NAME]; double price;
        if(sscanf(line,"%d,%d,%[^,],%lf",&restId,&itemId,itemName,&price) == 4){
            Restaurant *r = restaurant_head;
            while(r){
                if(r->id == restId){
                    if(r->menu_count < MAX_MENU_ITEMS){
                        r->menu[r->menu_count].id = itemId;
                        strncpy(r->menu[r->menu_count].name,itemName,MAX_NAME-1);
                        r->menu[r->menu_count].price = price;
                        r->menu_count++;
                    }
                    break;
                }
                r = r->next;
            }
        }
    }
    fclose(fp);
}

/* Save restaurants (ratings) */
void save_restaurants_to_csv(){
    FILE *fp = fopen("restaurants.csv","w");
    if(!fp) return;
    fprintf(fp,"ID,Name,AverageRating,RatingCount\n");
    Restaurant *r = restaurant_head;
    /* to keep IDs stable, we will write in the list order (IDs must already be correct) */
    while(r){
        fprintf(fp,"%d,%s,%.2f,%d\n", r->id, r->name, r->avg_rating, r->rating_count);
        r = r->next;
    }
    fclose(fp);
}

/* Save orders to CSV (persist after any change) */
void save_orders_to_csv(){
    FILE *fp = fopen("orders.csv","w");
    if(!fp) return;
    fprintf(fp,"OrderID,CustomerName,RestaurantID,CustomerType,BillAmount,Status\n");
    for(int i=0;i<orderCount;i++){
        fprintf(fp,"%d,%s,%d,%s,%.2f,%s\n",
            orders[i].orderId,
            orders[i].customerName,
            orders[i].restaurantId,
            (orders[i].ctype==PREMIUM) ? "Premium":"Regular",
            orders[i].billAmount,
            orders[i].status);
    }
    fclose(fp);
}

/* Load orders from CSV into orders[] (but DO NOT auto-advance here).
   We'll perform ONE auto-advance pass later at startup if desired.
*/
void load_orders_from_csv(){
    FILE *fp = fopen("orders.csv","r");
    if(!fp) return;
    char line[512];
    if(!fgets(line,sizeof(line),fp)){ fclose(fp); return; } /* skip header */
    while(fgets(line,sizeof(line),fp)){
        if(orderCount >= MAX_ORDERS) break;
        Order o; char ctypeStr[16];
        /* OrderID,CustomerName,RestaurantID,CustomerType,BillAmount,Status */
        if(sscanf(line,"%d,%[^,],%d,%[^,],%lf,%[^,\n]",
                  &o.orderId, o.customerName, &o.restaurantId, ctypeStr, &o.billAmount, o.status) >= 6){
            o.ctype = (str_ieq(ctypeStr,"Premium")) ? PREMIUM : REGULAR;
            if(str_ieq(o.status,"Placed")) o.statusIndex = 0;
            else if(str_ieq(o.status,"Preparing")) o.statusIndex = 1;
            else if(str_ieq(o.status,"Out for Delivery")) o.statusIndex = 2;
            else o.statusIndex = 3;
            o.seq = ++globalSeq; /* assign sequence for tie-breaking if re-inserted */
            orders[orderCount++] = o;
        }
    }
    fclose(fp);
}

/* ---------- Rating BST for display ---------- */
RatingNode *insert_rating_node(RatingNode *root, int id, char *name, double rating){
    if(!root){
        RatingNode *n = xmalloc(sizeof(RatingNode));
        n->id = id; strncpy(n->name,name,MAX_NAME-1); n->rating = rating;
        n->left = n->right = NULL;
        return n;
    }
    if(rating < root->rating) root->left = insert_rating_node(root->left,id,name,rating);
    else root->right = insert_rating_node(root->right,id,name,rating);
    return root;
}
void rebuild_rating_tree(){
    rating_root = NULL;
    Restaurant *r = restaurant_head;
    while(r){
        rating_root = insert_rating_node(rating_root,r->id,r->name,r->avg_rating);
        r = r->next;
    }
}
void show_top_rated(RatingNode *root){
    if(!root) return;
    show_top_rated(root->right);
    printf("%-20s\t%.2f\n", root->name, root->rating);
    show_top_rated(root->left);
}

/* ---------- Priority Queue Implementation ---------- */
OrderPQ *create_order_pq(int cap){
    OrderPQ *pq = xmalloc(sizeof(OrderPQ));
    pq->arr = xmalloc(sizeof(Order*)*cap);
    pq->size = 0; pq->capacity = cap;
    return pq;
}

/* Compare: return >0 if a has higher priority than b */
int order_cmp(Order *a, Order *b){
    int pa = (a->ctype==PREMIUM)?2:1;
    int pb = (b->ctype==PREMIUM)?2:1;
    if(pa != pb) return pa - pb;
    if(a->seq < b->seq) return 1; /* earlier order has priority */
    if(a->seq > b->seq) return -1;
    return 0;
}
void swap_ordptr(Order **a, Order **b){ Order *t=*a; *a=*b; *b=t; }

void heapify_up(OrderPQ *pq,int idx){
    if(idx==0) return;
    int p=(idx-1)/2;
    if(order_cmp(pq->arr[idx],pq->arr[p])>0){
        swap_ordptr(&pq->arr[idx], &pq->arr[p]);
        heapify_up(pq,p);
    }
}
void heapify_down(OrderPQ *pq,int idx){
    int l=2*idx+1, r=2*idx+2, largest=idx;
    if(l<pq->size && order_cmp(pq->arr[l],pq->arr[largest])>0) largest=l;
    if(r<pq->size && order_cmp(pq->arr[r],pq->arr[largest])>0) largest=r;
    if(largest!=idx){ swap_ordptr(&pq->arr[idx], &pq->arr[largest]); heapify_down(pq,largest); }
}

void pq_insert(OrderPQ *pq, Order *o){
    if(pq->size >= pq->capacity){
        /* expand */
        pq->capacity *= 2;
        pq->arr = realloc(pq->arr, sizeof(Order*)*pq->capacity);
    }
    pq->arr[pq->size++] = o;
    heapify_up(pq, pq->size - 1);
}

Order *pq_extract_max(OrderPQ *pq){
    if(pq->size==0) return NULL;
    Order *top = pq->arr[0];
    pq->arr[0] = pq->arr[pq->size-1];
    pq->size--;
    heapify_down(pq,0);
    return top;
}

/* ---------- Users / Interaction ---------- */
int login_user(char *nameOut, CustomerType *ctypeOut){
    char tmp[MAX_NAME];
    printf("Enter your name: ");
    if(!fgets(tmp, sizeof(tmp), stdin)) return 0;
    tmp[strcspn(tmp,"\n")] = 0;
    for(int i=0;i<userCount;i++){
        if(str_ieq(users[i].name, tmp)){
            strcpy(nameOut, users[i].name);
            *ctypeOut = str_ieq(users[i].type,"Premium") ? PREMIUM : REGULAR;
            printf("Welcome %s (%s)\n", users[i].name, users[i].type);
            return 1;
        }
    }
    printf("User not found. Please register first.\n");
    return 0;
}
void register_user(){
    char name[MAX_NAME], type[16], gender[10], phone[24];
    printf("Enter name: "); fgets(name,sizeof(name),stdin); name[strcspn(name,"\n")]=0;
    printf("Type (Regular/Premium): "); fgets(type,sizeof(type),stdin); type[strcspn(type,"\n")]=0;
    printf("Gender (Male/Female): "); fgets(gender,sizeof(gender),stdin); gender[strcspn(gender,"\n")]=0;
    printf("Phone: "); fgets(phone,sizeof(phone),stdin); phone[strcspn(phone,"\n")]=0;
    FILE *fp = fopen("users.csv","a");
    if(!fp) { printf("Cannot open users.csv for append\n"); return; }
    int id = userCount+1;
    fprintf(fp,"%d,%s,%s,%s,%s\n", id, name, type, gender, phone);
    fclose(fp);
    strncpy(users[userCount].name, name, MAX_NAME-1);
    strncpy(users[userCount].type, type, 15);
    strncpy(users[userCount].gender, gender, 9);
    strncpy(users[userCount].phone, phone, 23);
    users[userCount].id = id;
    userCount++;
    printf("Registered %s successfully\n", name);
}


/* ---------- Orders & Billing ---------- */
void compute_bill_for_order(Order *o, Restaurant *r){
    double subtotal = 0.0;
    while(1){
        int iid, qty;
        printf("Enter Item ID (0 to finish): ");
        if(scanf("%d", &iid)!=1){ getchar(); break; }
        if(iid==0){ getchar(); break; }
        printf("Qty: "); scanf("%d",&qty);
        if(iid <=0 || iid > r->menu_count){ printf("Invalid item id\n"); continue; }
        subtotal += r->menu[iid-1].price * qty;
    }
    int distance = (rand()%10) + 1;
    double deliveryFee = distance * 5.0;
    double tax = subtotal * (TAX_PERCENT/100.0);
    o->billAmount = subtotal + tax + deliveryFee;
    printf("\nSubtotal: ₹%.2f\nTax: ₹%.2f\nDelivery(₹5/km, %d km): ₹%.2f\nTotal: ₹%.2f\n",
        subtotal, tax, distance, deliveryFee, o->billAmount);
}

/* Insert order into orders[] and PQ (if not Delivered) */
void add_order_to_system(Order *o, OrderPQ *pq){
    if(orderCount < MAX_ORDERS){
        orders[orderCount++] = *o;
    } else {
        printf("Order storage full!\n");
        return;
    }
    if(o->statusIndex < 3){
        /* we need to store pointer to the order inside orders[] so it's persistent */
        Order *ptr = &orders[orderCount - 1];
        ptr->seq = o->seq; /* ensure seq */
        pq_insert(pq, ptr);
    }
    save_orders_to_csv();
}

/* Load pending orders into PQ */
void load_pending_orders_into_pq(OrderPQ *pq){
    for(int i=0;i<orderCount;i++){
        if(orders[i].statusIndex < 3){
            /* ensure seq is something meaningful: keep previous seq if present */
            if(orders[i].seq == 0) orders[i].seq = ++globalSeq;
            pq_insert(pq, &orders[i]);
        }
    }
}

/* Process next order from PQ */
void process_next_order(OrderPQ *pq){
    if(pq->size == 0){ printf("No pending orders to process.\n"); return; }

    /* show queue summary */
    printf("\nCurrent queue (top few):\n");
    int showN = pq->size < 10 ? pq->size : 10;
    for(int i=0;i<showN;i++){
        Order *o = pq->arr[i];
        printf(" - %s (%s) OrderID %d Status: %s\n", o->customerName,
            (o->ctype==PREMIUM)?"Premium":"Regular", o->orderId, o->status);
    }

    Order *o = pq_extract_max(pq);
    if(!o){ printf("No orders extracted.\n"); return; }

    printf("\nSelected OrderID %d: %s (%s)\n", o->orderId, o->customerName, (o->ctype==PREMIUM)?"Premium":"Regular");
    printf("Previous status: %s\n", o->status);

    if(o->statusIndex < 3) o->statusIndex++;
    strncpy(o->status, status_states[o->statusIndex], sizeof(o->status)-1);
    printf("Updated status: %s\n", o->status);

    /* find order in orders[] and update there (pq holds pointer into orders[] already) */
    for(int i=0;i<orderCount;i++){
        if(orders[i].orderId == o->orderId){
            orders[i].statusIndex = o->statusIndex;
            strncpy(orders[i].status, o->status, sizeof(orders[i].status)-1);
            break;
        }
    }

    /* if still pending (not Delivered) re-insert into PQ for next processing */
    if(o->statusIndex < 3){
        /* update seq to current to push later? keep same seq to preserve FIFO among same priority */
        pq_insert(pq, o);
    } else {
        /* Delivered: prompt for rating */
        printf("Order delivered. Please provide rating for the restaurant (1-5): ");
        double r;
        if(scanf("%lf",&r)!=1) r = 5.0;
        getchar();
        /* update restaurant rating */
        Restaurant *rest = restaurant_head;
        while(rest){
            if(rest->id == o->restaurantId){
                double total = rest->avg_rating * rest->rating_count + r;
                rest->rating_count++;
                rest->avg_rating = total / rest->rating_count;
                printf("Updated %s average rating: %.2f (count %d)\n", rest->name, rest->avg_rating, rest->rating_count);
                save_restaurants_to_csv();
                rebuild_rating_tree();
                break;
            }
            rest = rest->next;
        }
    }
    save_orders_to_csv();
}

/* ---------- Display functions ---------- */
void show_restaurants(){
    printf("\nRestaurants:\nID\tName\t\tRating\n");
    Restaurant *r = restaurant_head;
    while(r){
        printf("%d\t%-15s\t%.2f\n", r->id, r->name, r->avg_rating);
        r = r->next;
    }
}

void show_menu_for_rest(int restId){
    Restaurant *r = restaurant_head;
    while(r){ if(r->id == restId) break; r = r->next; }
    if(!r){ printf("Invalid restaurant\n"); return; }
    printf("\nMenu for %s\nID\tItem\t\tPrice\n", r->name);
    for(int i=0;i<r->menu_count;i++){
        printf("%d\t%-15s\t₹%.2f\n", r->menu[i].id, r->menu[i].name, r->menu[i].price);
    }
}

void show_all_orders(){
    printf("\nAll Orders:\nID\tCustomer\tRestaurant\tStatus\t\tAmount\n");
    for(int i=0;i<orderCount;i++){
        Restaurant *r = restaurant_head;
        while(r && r->id != orders[i].restaurantId) r = r->next;
        printf("%d\t%-10s\t%-12s\t%-15s\t₹%.2f\n",
            orders[i].orderId, orders[i].customerName,
            r ? r->name : "Unknown",
            orders[i].status, orders[i].billAmount);
    }
}
/* ---------- Cancel Order ---------- */
void remove_from_pq(OrderPQ *pq, int orderId) {
    // Linear search removal (since PQ size is small)
    for (int i = 0; i < pq->size; i++) {
        if (pq->arr[i]->orderId == orderId) {
            // Shift left
            for (int j = i; j < pq->size - 1; j++)
                pq->arr[j] = pq->arr[j + 1];
            pq->size--;
            return;
        }
    }
}


void cancel_order(OrderPQ *pq) {
    int oid;
    printf("Enter Order ID to cancel: ");
    scanf("%d", &oid);
    getchar();

    int found = 0;
    for (int i = 0; i < orderCount; i++) {
        if (orders[i].orderId == oid) {
            found = 1;
            if (orders[i].statusIndex >= 2) {
                printf("Cannot cancel — Order already %s.\n", orders[i].status);
                return;
            }
            strcpy(orders[i].status, "Cancelled");
            orders[i].statusIndex = 4; // cancelled
            remove_from_pq(pq, oid);
            printf("Order #%d cancelled successfully.\n", oid);
            save_orders_to_csv();
            return;
        }
    }

    if (!found) printf("Order ID not found.\n");
}

/* ---------- Visit Tracking Implementation ---------- */

/* Find a VisitNode (by userName + restaurantName) */
VisitNode *find_visit(VisitNode *root, char *userName, char *restaurantName) {
    if (!root) return NULL;
    int cmp = strcmp(userName, root->userName);
    if (cmp == 0) cmp = strcmp(restaurantName, root->restaurantName);

    if (cmp == 0) return root;
    else if (cmp < 0) return find_visit(root->left, userName, restaurantName);
    else return find_visit(root->right, userName, restaurantName);
}

/* Insert or increment visit count */
VisitNode *insert_visit(VisitNode *root, char *userName, char *gender, char *type, char *restaurantName) {
    if (!root) {
        VisitNode *n = xmalloc(sizeof(VisitNode));
        strcpy(n->userName, userName);
        strcpy(n->gender, gender);
        strcpy(n->type, type);
        strcpy(n->restaurantName, restaurantName);
        n->visitCount = 1;
        n->left = n->right = NULL;
        return n;
    }

    // --- Step 1: Gender-based splitting ---
    // Left = Male users, Right = Female users
    int genderCmp = strcasecmp(gender, root->gender);
    if (genderCmp != 0) {
        if (strcasecmp(gender, "Male") == 0) {
            root->left = insert_visit(root->left, userName, gender, type, restaurantName);
        } else {
            root->right = insert_visit(root->right, userName, gender, type, restaurantName);
        }
        return root;
    }

    // --- Step 2: Inside same gender, sort alphabetically by username and restaurant ---
    int nameCmp = strcmp(userName, root->userName);
    if (nameCmp == 0) nameCmp = strcmp(restaurantName, root->restaurantName);

    if (nameCmp == 0) {
        root->visitCount++;  // same user-restaurant pair → increment visit count
    } else if (nameCmp < 0) {
        root->left = insert_visit(root->left, userName, gender, type, restaurantName);
    } else {
        root->right = insert_visit(root->right, userName, gender, type, restaurantName);
    }

    return root;
}

/* ---------- Unique Order ID Generator ---------- */
int load_last_order_id() {
    FILE *fp = fopen("order_id_counter.txt", "r");
    if (!fp) return 1000;  // start from 1001 if file doesn’t exist
    int id = 1000;
    fscanf(fp, "%d", &id);
    fclose(fp);
    return id;
}

void save_last_order_id(int id) {
    FILE *fp = fopen("order_id_counter.txt", "w");
    if (!fp) return;
    fprintf(fp, "%d", id);
    fclose(fp);
}

/* Record visit (called when placing an order) */
void record_visit(char *userName, char *gender, char *type, char *restaurantName) {
    visit_root = insert_visit(visit_root, userName, gender, type, restaurantName);
    FILE *fp = fopen("visits.csv", "w");
    if (!fp) return;
    fprintf(fp, "User,Gender,Type,Restaurant,VisitCount\n");
    save_visits_to_csv(visit_root, fp);
    fclose(fp);
}

/* Recursive save */
void save_visits_to_csv(VisitNode *root, FILE *fp) {
    if (!root) return;
    save_visits_to_csv(root->left, fp);
    fprintf(fp, "%s,%s,%s,%s,%d\n",
            root->userName, root->gender, root->type, root->restaurantName, root->visitCount);
    save_visits_to_csv(root->right, fp);
}

/* Load from CSV at startup */
void load_visits_from_csv() {
    FILE *fp = fopen("visits.csv", "r");
    if (!fp) return;
    char line[256];
    fgets(line, sizeof(line), fp); // skip header
    while (fgets(line, sizeof(line), fp)) {
        char uname[MAX_NAME], gender[10], type[10], restName[MAX_NAME];
        int count;
        if (sscanf(line, "%[^,],%[^,],%[^,],%[^,],%d",
                   uname, gender, type, restName, &count) == 5) {
            for (int i = 0; i < count; i++) {
                visit_root = insert_visit(visit_root, uname, gender, type, restName);
            }
        }
    }
    fclose(fp);
}

/* Inorder traversal to show visits */
void display_visits_inorder(VisitNode *root) {
    if (!root) return;
    display_visits_inorder(root->left);
    printf("%-10s | %-8s | %-8s | %-15s | %d visits\n",
           root->userName, root->gender, root->type, root->restaurantName, root->visitCount);
    display_visits_inorder(root->right);
}

/* ---------- Main flow ---------- */
int main(){
    srand((unsigned)time(NULL));

    ensure_orders_file_exists();

    load_users();
    load_restaurants();
    load_menu();
    load_orders_from_csv(); /* load previous orders into orders[] (no auto-advance here) */
    load_visits_from_csv(); 
    nextOrderId = load_last_order_id() + 1;

    for(int i=0;i<orderCount;i++){
        if(orders[i].statusIndex < 3){
            orders[i].statusIndex++;
            strncpy(orders[i].status, status_states[orders[i].statusIndex], sizeof(orders[i].status)-1);
        }
    }
    save_orders_to_csv();

    /* Build rating tree for display */
    rebuild_rating_tree();

    /* Create PQ and load pending orders */
    orderPQ = create_order_pq(128);
    load_pending_orders_into_pq(orderPQ);

    int choice;
    while(1){
        printf("\n=== FOOD DELIVERY ===\n");
        printf("1. Show Restaurants\n2. Place Order\n3. Process Next Order (by priority)\n4. Show All Orders\n5. Show Top Rated\n6. Register User\n7. Cancel Order\n8. Show User Visit History\n9. Exit\n");

        printf("Choose: ");
        if(scanf("%d", &choice)!=1){ break; }
        getchar();
        if(choice==1){
            show_restaurants();
        } else if(choice==2){
            /* place order */
            char cust[MAX_NAME]; CustomerType ctype;
            if(!login_user(cust,&ctype)) continue;
            show_restaurants();
            printf("Choose Restaurant ID: ");
            int rid; scanf("%d",&rid); getchar();
            Restaurant *r = restaurant_head;
            while(r && r->id != rid) r = r->next;
            if(!r){ printf("Invalid restaurant\n"); continue; }
            show_menu_for_rest(rid);
            Order newO;
            newO.orderId = nextOrderId++;
            strncpy(newO.customerName,cust,MAX_NAME-1);
            newO.restaurantId = rid;
            newO.ctype = ctype;
            newO.statusIndex = 0;
            strncpy(newO.status, status_states[0], sizeof(newO.status)-1);
            newO.seq = ++globalSeq;
            compute_bill_for_order(&newO, r);
            add_order_to_system(&newO, orderPQ);
            printf("Order placed (ID %d)\n", newO.orderId);
            // After successfully placing the order
          char gender[10] = "Unknown";
        for(int i=0; i<userCount; i++){
        if(str_ieq(users[i].name, cust)){
            strcpy(gender, users[i].gender);
            break;
        }
    }
record_visit(cust, gender, (ctype==PREMIUM)?"Premium":"Regular", r->name);
printf("Visit recorded for %s at %s.\n", cust, r->name);
            save_last_order_id(newO.orderId);


        } else if(choice==3){
            process_next_order(orderPQ);
        } else if(choice==4){
            show_all_orders();
        } else if(choice==5){
            printf("\nTop Rated Restaurants:\n");
            rebuild_rating_tree();
            show_top_rated(rating_root);
        }else if(choice==6){
            register_user();
        } else if(choice==7){
            cancel_order(orderPQ);
        } else if(choice==8){
            printf("\n=== USER VISIT HISTORY ===\n");
            display_visits_inorder(visit_root);
        } else if(choice==9){
            printf("Exiting...\n");
            break;
        }else {
            printf("Invalid choice\n");
        }
    }

    return 0;
}
