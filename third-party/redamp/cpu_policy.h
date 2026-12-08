#ifndef REDAMP_CPU_POLICY_H
#define REDAMP_CPU_POLICY_H
/* Foreground-only, optional stock-frequency performance governor. */
void cpu_policy_recover(void);
void cpu_policy_update(int enabled);
void cpu_policy_log(void);
#endif
