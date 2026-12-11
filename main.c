#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "store.h"

int main()
{
    char line[132];

    while (fgets(line, sizeof(line), stdin)) {
        char *args[5];
        int cnt = 0;

        for (char *word = strtok(line, " \t\r\n"); word && cnt < 5;
             word = strtok(NULL, " \t\r\n")) {
            args[cnt++] = word;
        }

        if (cnt == 0) continue;

        const char *cmd = args[0];

        if (!strcmp(cmd, "IMPORT")) import_stock(args[1]);
        else if (!strcmp(cmd, "PRICE")) set_price(args[1], atoi(args[2]));
        else if (!strcmp(cmd, "QUERY")) query(args[1]);
        else if (!strcmp(cmd, "REPORT")) report();
        else if (!strcmp(cmd, "CART")) open_cart(args[1]);
        else if (!strcmp(cmd, "ADD")) add(args[1], args[2], atoi(args[3]));
        else if (!strcmp(cmd, "CHECKOUT")) checkout(args[1]);
        else if (!strcmp(cmd, "PROMO")) promotion(args[1], atoi(args[2]), args[3], atoi(args[4]));
        else if (!strcmp(cmd, "SAVE")) save(args[1]);
        else if (!strcmp(cmd, "LOAD")) load(args[1]);
        else if (!strcmp(cmd, "QUIT")) {
            puts("BYE");
            break;
        }
    }

    clear_store();
    return 0;
}
