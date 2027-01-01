// cam_pick.hpp - which camera the HUD shows: the phone's (latched, hud264_main.cpp) or the map's by GPS (CamRank) (2026-12-23)
// The one shown stays until it is over; the other takes its place only when it is kNearerM nearer. The two see the same
// camera at slightly different distances: after one is over, the next must be more than kNextM away until kNextM are driven,
// so a camera just reached does not come back from the other source.
#ifndef HUD264_CAM_PICK_HPP
#define HUD264_CAM_PICK_HPP

// the phone's next step is a real turn (Android Auto types 7-12: left, right, sharp, U-turn; not a slight one, a fork or a
// ramp, which can be the camera's own road) before the camera: the car leaves the camera's road first
inline bool turnsBefore(int type, double turnM, double camM) { return type >= 7 && type <= 12 && turnM >= 0 && camM > turnM + 40; }

// turnsBefore() with a memory (own F10, 2026-12-27: with the phone guiding, a camera just behind the next crossing went on and off
// every second, and one behind a turn whose distance the phone no longer renewed stayed off). A camera is hidden when the turn
// comes more than kFarM before it for kSureS; it comes back, or is shown at first, when that is not more than kNearM: a crossing's own
// camera hangs behind it.
class TurnHide {
public:
    TurnHide() : idx_(-1), hide_(false), since_(-1) {}
    void reset() { idx_ = -1; hide_ = false; since_ = -1; }
    bool hide(int idx, int type, double turnM, double camM, double now) {
        const bool turn = type >= 7 && type <= 12 && turnM >= 0;
        const double before = turn ? camM - turnM : -1e9;
        if (idx != idx_) { idx_ = idx; hide_ = before > kNearM; since_ = -1; return hide_; }
        const bool other = hide_ ? before <= kNearM : before > kFarM;
        if (!other) since_ = -1;
        else if (since_ < 0) since_ = now;
        else if (now - since_ >= kSureS) { hide_ = !hide_; since_ = -1; }
        return hide_;
    }
private:
    static const int kNearM = 80, kFarM = 150;
    static constexpr double kSureS = 2.5;    // the phone's step and its distance come in two messages
    int idx_;
    bool hide_;
    double since_;
};

class CamPick {
public:
    enum Src { kNone = 0, kPhone = 1, kGps = 2 };
    CamPick() : src_(kNone), endOdo_(-1e9), lastM_(0) {}
    void reset() { src_ = kNone; endOdo_ = -1e9; }

    // metres left to the phone's / the GPS camera (below 0 = none), metres driven in all, the end distance
    Src choose(double phoneM, double gpsM, double odoM, double endM) {
        if ((src_ == kPhone && phoneM < 0) || (src_ == kGps && gpsM < 0)) { src_ = kNone; if (lastM_ <= kNextM) endOdo_ = odoM; }   // lost farther away: not over
        const double least = odoM - endOdo_ < kNextM ? kNextM : endM;
        const bool p = phoneM > least, g = gpsM > least;
        if (src_ == kNone) src_ = p && (!g || phoneM <= gpsM) ? kPhone : g ? kGps : kNone;
        else if (src_ == kPhone && g && gpsM < phoneM - kNearerM) src_ = kGps;
        else if (src_ == kGps && p && phoneM < gpsM - kNearerM) src_ = kPhone;
        lastM_ = src_ == kPhone ? phoneM : src_ == kGps ? gpsM : 1e9;
        return src_;
    }

private:
    static const int kNearerM = 150, kNextM = 150;
    Src src_;
    double endOdo_, lastM_;                  // where the last one ended; metres left to the one shown
};

#endif