/*
 *    Autor: xbai
 *    Date: 2026/12/12
 */

#pragma once

/* Shared by the C and C++ sides, so this header stays plain C. */
typedef struct
{
    int year;       /* 2000..2099 */
    int month;      /* 1..12     */
    int day;        /* 1..31     */
    int hour;       /* 0..23     */
    int minute;     /* 0..59     */
    int second;     /* 0..59     */
    int weekday;    /* 0..6      */
} rtc_time_t;
