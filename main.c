#include "Food_del.h"

int main(int argc, char *argv[]){
    srand((unsigned)time(NULL));
    global_max_menu_items = DEFAULT_MAX_MENU_ITEMS;
    if(argc > 1){
        global_max_menu_items = atoi(argv[1]);
        if(global_max_menu_items <= 0){
            printf("Invalid MAX_MENU_ITEMS value. Using default: %d\n", DEFAULT_MAX_MENU_ITEMS);
            global_max_menu_items = DEFAULT_MAX_MENU_ITEMS;
        } else {
            printf("MAX_MENU_ITEMS set to: %d\n", global_max_menu_items);
        }
    }
    /* Optional second arg: tax percent (e.g. 5 or 8.5) */
    if(argc > 2){
        double t = atof(argv[2]);
        if(t < 0.0 || t > 100.0){
            printf("Invalid tax percent '%s'. Using default %.2f%%\n", argv[2], DEFAULT_TAX_PERCENT);
            global_tax_percent = DEFAULT_TAX_PERCENT;
        } else {
            global_tax_percent = t;
            printf("Tax percent set to: %.2f%% (from command line)\n", global_tax_percent);
        }
    } else {
        printf("Tax percent: %.2f%% (default)\n", global_tax_percent);
    }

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

