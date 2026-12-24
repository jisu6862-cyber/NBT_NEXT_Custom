/* The head unit's MOST diagnostic tunnel (FBlock 06, instance F0, function 050), the way myNBT's readers reach the engine
 * (apps/boost-and-torque/reader). The head unit wraps the request in its routine 31 01 0F0B and passes it to the unit:
 *   to the tunnel:   63 F0 31 01 0F 0B <unit> <len hi> <len lo> <UDS request>
 *   its answer:      F0 63 71 01 0F 0B <unit> <len hi> <len lo> <UDS answer>      (or F0 63 7F 31 <reason>)
 * No OBD cable and no Ethernet are needed: it goes over the car's own MOST ring. One request at a time; the tunnel has
 * no transaction number, so an answer is taken only from the unit asked and for the service asked. 2026-12-18 */
#ifndef CARDIAG_TUNNEL_H
#define CARDIAG_TUNNEL_H
#ifdef __cplusplus
extern "C" {
#endif
enum { T_TIMEOUT = -2, T_LINK = -3, T_REFUSED = -5 };
/* 0 ready, T_LINK: MOST did not come up, T_REFUSED: the registry has no tunnel. wait_ms: how long to wait for both */
int tunnel_open(int wait_ms);
/* the UDS bytes of the unit's answer (a 7F refusal too) into a; its length, or T_* */
int tunnel_ask(unsigned unit, const unsigned char* q, unsigned n, unsigned char* a, unsigned cap, int wait_ms);
/* what the head unit said when it refused the routine (the byte after 7F 31), 0 if nothing */
unsigned tunnel_reason(void);
#ifdef __cplusplus
}
#endif
#endif
