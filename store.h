#ifndef STORE_H
#define STORE_H

// 商品批次
typedef struct Batch {
    int id, qty, cost;
    struct Batch *next;
} Batch;

// 商品
typedef struct Product {
    char id[16], name[32];
    int price, stock, slot;
    Batch *head, *tail;
    struct Product *next;
} Product;

// 購物車
typedef struct {
    char id[16];
    int qty[100];
} Cart;

void import_stock(const char *path);
void set_price(const char *id, int price);
void query(const char *id);
void report(void);
void save(const char *path);
void load(const char *path);
void clear_store(void);
void promotion(const char *a, int n, const char *b, int percent);
void open_cart(const char *id);
void add(const char *cart_id, const char *product_id, int qty);
void checkout(const char *id);

#endif
