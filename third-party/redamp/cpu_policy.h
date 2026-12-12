#ifndef REDAMP_CPU_POLICY_H
#define REDAMP_CPU_POLICY_H
/* Foreground-only: 0 normal, 1 performance, 2 conservative frequency cap. */
void cpu_policy_recover(void);
void cpu_policy_update(int enabled);
void cpu_policy_log(void);
#endif
