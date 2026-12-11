#include "store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Product *products;
static int product_count, next_batch = 1;
static int revenue, cogs, gift_cost;
static Cart carts[10];
static struct {
    Product *trigger, *discounted;
    int threshold, percent;
} promo;

static void *allocate(size_t size)
{
    void *node = malloc(size);
    if (!node) exit(EXIT_FAILURE);

    return node;
}

static Product *find_product(const char *id)
{
    for (Product *p = products; p; p = p->next) {
        if (!strcmp(p->id, id)) return p;
    }

    return NULL;
}

// 商品按 ID 排序，購物車使用固定的 slot 記錄數量
static Product *get_product(const char *id, const char *name)
{
    Product **link = &products;

    while (*link && strcmp((*link)->id, id) < 0) {
        link = &(*link)->next;
    }

    if (*link && !strcmp((*link)->id, id)) return *link;

    Product *p = allocate(sizeof(*p));

    *p = (Product){.price = -1, .slot = product_count++, .next = *link};
    strcpy(p->id, id);
    strcpy(p->name, name);

    *link = p;

    return p;
}

static void append_batch(Product *p, int id, int qty, int cost)
{
    Batch *b = allocate(sizeof(*b));

    *b = (Batch){.id = id, .qty = qty, .cost = cost};

    if (p->tail) {
        p->tail->next = b;
    } else {
        p->head = b;
    }

    p->tail = b;
    p->stock += qty;
}

static void remove_head(Product *p)
{
    Batch *old = p->head;
    p->head = old->next;

    if (!p->head) p->tail = NULL;

    free(old);
}

void clear_store(void)
{
    while (products) {
        Product *next = products->next;

        while (products->head) {
            remove_head(products);
        }

        free(products);
        products = next;
    }

    memset(carts, 0, sizeof(carts));
    promo.trigger = promo.discounted = NULL;
    product_count = revenue = cogs = gift_cost = 0;
    next_batch = 1;
}

void import_stock(const char *path)
{
    FILE *f = fopen(path, "r");

    if (!f) {
        puts("ERR FILE_OPEN");
        return;
    }

    char line[132];
    int count = 0;

    while (fgets(line, sizeof(line), f)) {
        char *name_marker = strstr(line, "###");
        char *qty_marker = strstr(name_marker + 3, "@@@");
        char *cost_marker = strstr(qty_marker + 3, "&&&");
        *name_marker = *qty_marker = *cost_marker = '\0';

        Product *p = get_product(line, name_marker + 3);
        append_batch(p, next_batch++, atoi(qty_marker + 3), atoi(cost_marker + 3));
        count++;
    }

    fclose(f);
    printf("OK IMPORT %d\n", count);
}

void set_price(const char *id, int price)
{
    Product *p = find_product(id);

    if (!p) {
        puts("ERR NO_PRODUCT");
        return;
    }

    p->price = price;
    printf("OK PRICE %s %d\n", id, price);
}

void query(const char *id)
{
    Product *p = find_product(id);

    if (!p) {
        puts("ERR NO_PRODUCT");
        return;
    }

    printf("QUERY %s %s price=", id, p->name);
    if (p->price < 0) printf("none");
    else printf("%d", p->price);
    printf(" stock=%d\n", p->stock);

    for (Batch *b = p->head; b; b = b->next) {
        printf("  #%d qty=%d cost=%d\n", b->id, b->qty, b->cost);
    }
}

void report(void)
{
    puts("REPORT");

    for (Product *p = products; p; p = p->next) {
        if (!p->stock) continue;

        int value = 0;

        for (Batch *b = p->head; b; b = b->next) {
            value += b->qty * b->cost;
        }

        printf("  %s stock=%d value=%d\n", p->id, p->stock, value);
    }

    printf("REVENUE %d\nCOGS %d\nGIFTCOST %d\nPROFIT %d\n",
           revenue, cogs, gift_cost, revenue - cogs - gift_cost);
}

static void set_promo(const char *a, int n, const char *b, int percent)
{
    promo.trigger = find_product(a);
    promo.threshold = n;
    promo.discounted = find_product(b);
    promo.percent = percent;
}

void promotion(const char *a, int n, const char *b, int percent)
{
    set_promo(a, n, b, percent);
    puts("OK PROMO");
}

static Cart *find_cart(const char *id)
{
    for (int i = 0; i < 10; i++) {
        if (!strcmp(carts[i].id, id)) return &carts[i];
    }

    return NULL;
}

void open_cart(const char *id)
{
    Cart *cart = find_cart("");

    *cart = (Cart){0};
    strcpy(cart->id, id);

    printf("OK CART %s\n", id);
}

void add(const char *cart_id, const char *product_id, int qty)
{
    Cart *cart = find_cart(cart_id);

    if (!cart) {
        puts("ERR NO_CART");
        return;
    }

    Product *p = find_product(product_id);

    if (!p) {
        puts("ERR NO_PRODUCT");
        return;
    }

    cart->qty[p->slot] += qty;
    printf("OK ADD %s %s %d\n", cart_id, product_id, cart->qty[p->slot]);
}

static int take_fifo(Product *p, int qty)
{
    int cost = 0;
    p->stock -= qty;

    while (qty > 0) {
        Batch *b = p->head;
        int taken = qty < b->qty ? qty : b->qty;

        cost += taken * b->cost;
        qty -= taken;
        b->qty -= taken;

        if (!b->qty) remove_head(p);
    }

    return cost;
}

static Product *choose_gift(void)
{
    Product *best = NULL;

    for (Product *p = products; p; p = p->next) {
        if (!p->stock || p->price < 0) continue;

        if (!best || p->price - p->head->cost < best->price - best->head->cost)
            best = p;
    }

    return best;
}

void checkout(const char *id)
{
    Cart *cart = find_cart(id);

    if (!cart) {
        puts("ERR NO_CART");
        return;
    }

    cart->id[0] = '\0'; // 結帳後關閉購物車，仍可讀取本次數量

    for (Product *p = products; p; p = p->next) {
        int qty = cart->qty[p->slot];
        if (!qty) continue;
        if (p->price < 0) {
            puts("ERR NO_PRICE");
            return;
        }

        if (qty > p->stock) {
            printf("ERR INSUFFICIENT %s\n", p->id);
            return;
        }
    }

    // 整台車檢查完，再計價與扣庫存
    int discount = promo.trigger && cart->qty[promo.trigger->slot] >= promo.threshold;
    int total = 0, cost = 0, gifts = 0;

    printf("RECEIPT %s\n", id);

    for (Product *p = products; p; p = p->next) {
        int qty = cart->qty[p->slot];
        if (!qty) continue;

        int percent = discount && p == promo.discounted ? promo.percent : 100;
        int subtotal = (p->price * qty * percent + 50) / 100;

        printf("  %s x%d @%d", p->id, qty, p->price);
        if (percent != 100) printf(" *%d%%", percent);
        printf(" = %d\n", subtotal);

        total += subtotal;
        cost += take_fifo(p, qty);
    }

    printf("TOTAL %d\nCOST %d\n", total, cost);

    int earned = total / 1000, given = 0;

    // 每送一件都要根據剩餘批次重選贈品
    while (given < earned) {
        Product *p = choose_gift();
        if (!p) break;

        int unit_cost = take_fifo(p, 1);
        printf("GIFT %s @%d\n", p->id, unit_cost);
        gifts += unit_cost;
        given++;
    }

    if (!given) puts("GIFT none");
    if (given < earned) printf("GIFT_SHORT %d\n", earned - given);
    printf("PROFIT %d\n", total - cost - gifts);

    revenue += total;
    cogs += cost;
    gift_cost += gifts;
}

void save(const char *path)
{
    FILE *f = fopen(path, "w");

    if (!f) {
        puts("ERR FILE_OPEN");
        return;
    }

    fprintf(f, "NEXT_BATCH %d\nPRODUCTS %d\n", next_batch, product_count);
    int batches = 0;

    for (Product *p = products; p; p = p->next) {
        fprintf(f, "%s %d\n%s\n", p->id, p->price, p->name);

        for (Batch *b = p->head; b; b = b->next) {
            batches++;
        }
    }

    fprintf(f, "PROMO %d\n", promo.trigger != NULL);
    if (promo.trigger)
        fprintf(f, "%s %d %s %d\n", promo.trigger->id, promo.threshold,
                promo.discounted->id, promo.percent);

    fprintf(f, "TOTALS %d %d %d\nBATCHES %d\n", revenue, cogs, gift_cost, batches);

    for (Product *p = products; p; p = p->next) {
        for (Batch *b = p->head; b; b = b->next) {
            fprintf(f, "%s %d %d %d\n", p->id, b->id, b->qty, b->cost);
        }
    }

    fclose(f);
    puts("OK SAVE");
}

// 確認能開檔後才清除舊資料
void load(const char *path)
{
    FILE *f = fopen(path, "r");

    if (!f) {
        puts("ERR FILE_OPEN");
        return;
    }

    clear_store();

    char line[132], id[16];
    int count;
    fgets(line, sizeof(line), f);
    sscanf(line, "NEXT_BATCH %d", &next_batch);

    fgets(line, sizeof(line), f);
    sscanf(line, "PRODUCTS %d", &count);

    for (int i = 0; i < count; i++) {
        int price;
        fgets(line, sizeof(line), f);
        sscanf(line, "%15s %d", id, &price);
        fgets(line, sizeof(line), f);
        line[strcspn(line, "\r\n")] = '\0';
        get_product(id, line)->price = price;
    }

    fgets(line, sizeof(line), f);
    sscanf(line, "PROMO %d", &count);
    if (count) {
        char other[16];
        int n, percent;
        fgets(line, sizeof(line), f);
        sscanf(line, "%15s %d %15s %d", id, &n, other, &percent);
        set_promo(id, n, other, percent);
    }

    fgets(line, sizeof(line), f);
    sscanf(line, "TOTALS %d %d %d", &revenue, &cogs, &gift_cost);

    fgets(line, sizeof(line), f);
    sscanf(line, "BATCHES %d", &count);

    for (int i = 0; i < count; i++) {
        int batch_id, qty, cost;
        fgets(line, sizeof(line), f);
        sscanf(line, "%15s %d %d %d", id, &batch_id, &qty, &cost);
        append_batch(find_product(id), batch_id, qty, cost);
    }

    fclose(f);
    puts("OK LOAD");
}
