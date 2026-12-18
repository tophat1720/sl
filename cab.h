#ifndef SL_CAB_H
#define SL_CAB_H

struct options {
    int interactive, winter, wrong_way, extra_long;
    int little, c51, accident, fly;
};

int drive(struct options options, const int *classic_x);

#endif
