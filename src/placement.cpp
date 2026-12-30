#include "placement.h"

#include <algorithm>
#include <cmath>

namespace prune {
namespace {

// Reserve room for the little roll and hop. The transparent window padding
// itself may overlap the taskbar, the resting body must stay inside rcWork.
constexpr double above = .85, below = .54;
constexpr double settleSeconds = .18;
constexpr double acceleration = 22; // heights per second squared
constexpr double airDrag = .30;
// Scale the entire voluntary arc, including its bounces. Scaling velocity
// and acceleration together preserves the time available for a full turn.
constexpr double jumpScale = .5;

struct Bounds { double left, top, right, bottom; };

Bounds bounds(const Monitor& m, int h, bool gravity, bool crawler) {
    const double side = crawler ? .77 : .69;
    return {m.left + std::ceil(side*h), m.top + std::ceil(above*h),
            m.right - std::ceil(side*h), m.bottom - std::ceil((gravity ? .505 : below)*h)};
}

int fit(const Monitor& m,bool crawler) {
    const double side = crawler ? .77 : .69;
    return std::min(int((m.right - m.left - 2)/(2*side)),
                    int((m.bottom - m.top - 2)/(above+below)));
}

// Approach the common edge gradually if the work areas differ in height
// or offset. A top-aligned drag can then cross without jumping sideways.
double corridor(double v, double loA, double hiA, double loB, double hiB,
                double outsideA, double outsideB) {
    const double lo = std::max(loA - 2*outsideA, loB - 2*outsideB);
    const double hi = std::min(hiA + 2*outsideA, hiB + 2*outsideB);
    if (lo <= hi) return std::clamp(v, lo, hi);
    return outsideA <= outsideB ? std::clamp(v, loA, hiA) : std::clamp(v, loB, hiB);
}

double distance(const Monitor& m, double x, double y) {
    const auto dx = std::max({m.left-x, 0., x-m.right});
    const auto dy = std::max({m.top-y, 0., y-m.bottom});
    return std::hypot(dx, dy);
}

void limit(double& x, double& y, double speed) {
    const double v = std::hypot(x, y);
    if (v > speed) {
        x *= speed/v;
        y *= speed/v;
    }
}

// Integrate exponential drag exactly. Reflect the overshoot as well as the
// velocity, so a late frame doesn't make the body stick to an edge.
void integrate(double& p, double& v, double lo, double hi, double dt,
               double friction = 7, double restitution = .38, double cutoff = 2) {
    const double decay = std::exp(-friction*dt);
    p += v * (1-decay) / friction;
    v *= decay;
    if (p < lo || p > hi) {
        const double edge = std::clamp(p, lo, hi);
        p = std::clamp(edge + (edge-p)*restitution, lo, hi);
        v *= -restitution;
    }
    if (std::abs(v) < cutoff) v = 0;
}
} // namespace

double Placement::correction() const {
    return settling_ * settling_ * (3 - 2*settling_);
}

int Placement::x() const { return int(std::lround(x_ + dx_*correction())); }
int Placement::y() const { return int(std::lround(y_ + dy_*correction())); }
int Placement::height() const { return int(std::lround(height_ + dh_*correction())); }

int Placement::minX() const { return int(bounds(screens_[active_], height_, gravity_, crawler_).left); }
int Placement::maxX() const { return int(bounds(screens_[active_], height_, gravity_, crawler_).right); }
int Placement::minY() const { return int(bounds(screens_[active_], height_, gravity_, crawler_).top); }
void Placement::project(double x,double y,double vx,double vy,int h,bool attached,
                        bool travelling,bool rolling,float impact,double g){
    if(held_)return;
    if(!external_)freeze();
    external_=true;attached_=attached;travelling_=travelling;externalRoll_=rolling;
    x_=x;y_=y;vx_=vx;vy_=vy;impact_=impact;acceleration_=float(g);
    active_=nearest(x,y);height_=h;resumePark_=false;settling_=0;
}
void Placement::unbind(){
    if(!external_)return;
    external_=false;
    // Retain velocity when a platform disappears or exploration is disabled.
    active_=nearest(x_,y_);
    park();
    impact_=0;
}
int Placement::floorY() const {
    if(external_&&attached_)return y();
    return int(bounds(screens_[active_], height_, gravity_, crawler_).bottom); }

bool Placement::sameScreen(const Placement& other) const {
    const auto& a = screens_[active_];
    const auto& b = other.screens_[other.active_];
    return a.left == b.left && a.right == b.right && a.top == b.top && a.bottom == b.bottom;
}

int Placement::pixels(const Monitor& m) const {
    const int desired = (dip_ * m.dpi + 48)/96;
    return std::max(1, std::min(desired, fit(m,crawler_)));
}

int Placement::nearest(double x, double y) const {
    int result = 0;
    double best = distance(screens_[0], x, y);
    for (int i = 0; i < int(screens_.size()); ++i) {
        const auto& m = screens_[i];
        if (x >= m.left && x < m.right && y >= m.top && y < m.bottom)
            return i;
        const double d = distance(m, x, y);
        if (d < best) { result = i; best = d; }
    }
    return result;
}

void Placement::park() {
    const auto& m = screens_[active_];
    height_ = pixels(m);
    const auto b = bounds(m, height_, gravity_, crawler_);
    x_ = std::clamp(x_, b.left, b.right);
    y_ = std::clamp(y_, b.top, b.bottom);
}

void Placement::screens(const std::vector<Monitor>& monitors) {
    std::vector<Monitor> valid;
    for (auto m : monitors) {
        if (m.right-m.left < 4 || m.bottom-m.top < 4) continue;
        if (m.dpi <= 0 || m.dpi > 960) m.dpi = 96;
        valid.push_back(m);
    }
    if (valid.empty()) return; // transient during display reconfiguration
    if (valid.size() == screens_.size() &&
        std::equal(valid.begin(), valid.end(), screens_.begin(),
            [](const Monitor& a, const Monitor& b) {
                return a.left == b.left && a.right == b.right && a.top == b.top
                    && a.bottom == b.bottom && a.dpi == b.dpi;
            })) return;
    screens_.swap(valid);
    if (held_) follow();
    else restore(x(), y(), dip_, true);
    vx_ = vy_ = 0;
}

void Placement::restore(int x, int y, int dip, bool saved) {
    external_=false;
    roll_={};
    detach();
    stopWalk();
    flightScale_ = 1;
    leapDuration_ = 0;
    held_ = resumePark_ = false;
    impact_ = 0;
    vx_ = vy_ = settling_ = 0;
    dip_ = std::clamp(dip, 32, 220);
    active_ = saved ? nearest(x, y) : 0;
    const auto& m = screens_[active_];
    x_ = saved ? x : m.right - pixels(m)*.83;
    y_ = saved ? y : m.bottom - pixels(m)*.72;
    park();
}

void Placement::resize(int dip) {
    const bool onFloor=gravity_&&!held_&&grounded();
    dip_ = std::clamp(dip, 32, 220);
    if (held_) follow();
    else {
        restore(x(), y(), dip_, true);
        if(onFloor)y_=floorY();
    }
}

void Placement::center() {
    const auto& m = screens_[active_];
    restore(m.left + (m.right-m.left)/2, m.top + (m.bottom-m.top)/2, dip_, true);
}

void Placement::grab(int px, int py) {
    external_=false;
    roll_={};
    detach();
    stopWalk();
    flightScale_ = 1;
    leapDuration_ = 0;
    resumePark_ = false;
    impact_ = 0;
    x_ = x();
    y_ = y();
    height_ = grabHeight_ = height();
    pointerX_ = px;
    pointerY_ = py;
    offsetX_ = x_ - px;
    offsetY_ = y_ - py;
    vx_ = vy_ = settling_ = 0;
    held_ = true;
}

void Placement::follow() {
    // Interpolate between the two positions where the pet fits completely
    // on either side. Measure distances in pointer space to preserve the grip
    // even if picked up off-centre. Use 4px steps to limit surface rebuilds.
    const double cx = pointerX_ + offsetX_, cy = pointerY_ + offsetY_;
    active_ = nearest(cx, cy);
    const auto& home = screens_[active_];
    const int h = pixels(home);
    const auto a = bounds(home, h, gravity_, crawler_);
    const double ax = pointerX_ + offsetX_*h/grabHeight_;
    const double ay = pointerY_ + offsetY_*h/grabHeight_;
    height_ = h;
    x_ = std::clamp(ax, a.left, a.right);
    y_ = std::clamp(ay, a.top, a.bottom);
    for (const auto& n : screens_) {
        if (&n == &home) continue;
        const int k = pixels(n);
        const auto b = bounds(n, k, gravity_, crawler_);
        const double bx = pointerX_ + offsetX_*k/grabHeight_;
        const double by = pointerY_ + offsetY_*k/grabHeight_;
        const int gap = std::max(home.dpi, n.dpi);
        double from = 0, to = 0;
        const bool horizontal = cy >= n.top && cy < n.bottom &&
                                (n.right <= home.left || home.right <= n.left);
        if (horizontal) {
            if (n.right <= home.left && home.left - n.right <= gap) {
                from = a.left - ax;
                to = bx - b.right;
            } else if (n.left >= home.right && n.left - home.right <= gap) {
                from = ax - a.right;
                to = b.left - bx;
            }
        } else if (cx >= n.left && cx < n.right) {
            if (n.bottom <= home.top && home.top - n.bottom <= gap) {
                from = a.top - ay;
                to = by - b.bottom;
            } else if (n.top >= home.bottom && n.top - home.bottom <= gap) {
                from = ay - a.bottom;
                to = b.top - by;
            }
        }
        if (from <= 0) continue;
        const double size = h + (k-h)*from / (from + std::max(0., to));
        const int low = std::min(h,k), high = std::max(h,k);
        const int step = low + int(std::lround((size-low)/4))*4;
        height_ = high-size < 2 ? high : std::clamp(step, low, high);
        height_ = std::min({height_, fit(home,crawler_), fit(n,crawler_)});
        x_ = pointerX_ + offsetX_*height_/grabHeight_;
        y_ = pointerY_ + offsetY_*height_/grabHeight_;
        const auto p = bounds(home, height_, gravity_, crawler_), q = bounds(n, height_, gravity_, crawler_);
        if (horizontal) {
            const double da = std::max({home.left-x_, 0., x_-home.right});
            const double db = std::max({n.left-x_, 0., x_-n.right});
            y_ = corridor(y_, p.top, p.bottom, q.top, q.bottom, da, db);
        } else {
            const double da = std::max({home.top-y_, 0., y_-home.bottom});
            const double db = std::max({n.top-y_, 0., y_-n.bottom});
            x_ = corridor(x_, p.left, p.right, q.left, q.right, da, db);
        }
        active_ = nearest(x_, y_);
        break;
    }
}

void Placement::drag(int px, int py, float dt) {
    if (!held_) return;
    const double t = std::max(.001, double(dt));
    const double weight = 1 - std::exp(-t/.045);
    vx_ += weight * ((double(px)-pointerX_)/t - vx_);
    vy_ += weight * ((double(py)-pointerY_)/t - vy_);
    pointerX_ = px;
    pointerY_ = py;
    follow();
    limit(vx_, vy_, height_*(gravity_ ? 27. : 8.));
}

void Placement::release(float quiet) {
    if (!held_) return;
    held_ = false;
    const double tail = std::clamp(1 - (quiet-.015)/.105, 0., 1.);
    vx_ *= tail*tail;
    vy_ *= tail*tail;
    settle();
    if (crawler_) {
        // Judge the velocity after the release delay. Pausing the hand
        // before letting go always produces the ordinary one-contact drop.
        const double threshold=std::max(5.5*height_,240.*screens_[active_].dpi/96.);
        thrown_=gravity_ && std::hypot(vx_,vy_)>=threshold;
        if(thrown_) {
            // Give a low, sideways flick enough lift to clear the floor.
            if(floorY()-y_<.1*height_ && std::abs(vx_)>=threshold && vy_<1.25*height_)
                vy_=std::min(vy_,-.30*std::abs(vx_));
            limit(vx_,vy_,22.*height_);
        } else {
            if (gravity_) vy_ = std::max(0., vy_);
            limit(vx_, vy_, height_*3.);
        }
    } else limit(vx_, vy_, height_*(gravity_ ? 22. : 5.5));
    if (std::hypot(vx_, vy_) < 20) vx_ = vy_ = 0;
}

void Placement::settle() {
    resumePark_ = false;
    const double oldX = x_, oldY = y_, oldH = height_;
    park();
    dx_ = oldX - x_;
    dy_ = oldY - y_;
    dh_ = oldH - height_;
    settling_ = (dx_ || dy_ || dh_) ? 1 : 0;
}

void Placement::freeze() {
    external_=false;
    roll_={};
    detach();
    stopWalk();
    flightScale_ = 1;
    leapDuration_ = 0;
    if (settling_ > 0) {
        x_ = x();
        y_ = y();
        height_ = height();
        resumePark_ = true;
    }
    vx_ = vy_ = settling_ = impact_ = 0;
}

void Placement::gravity(bool enabled) {
    if (gravity_ == enabled) return;
    freeze();
    gravity_ = enabled;
    if (held_) follow();
    else {
        resumePark_ = false;
        park();
    }
}

bool Placement::grounded() const {
    if(external_)return attached_;
    return gravity_ && !held_ && !wall_.side && !thrown_ && vy_ == 0 && !resumePark_ && settling_ == 0
        && y_ >= bounds(screens_[active_], height_, true, crawler_).bottom;
}

void Placement::crawler(bool enabled) {
    if (crawler_ == enabled) return;
    freeze();
    crawler_ = enabled;
}

bool Placement::climb(int side,float heights) {
    if(!screenGrip_||!crawler_||!grounded()||moving()||(side!=-1&&side!=1)||
       !std::isfinite(heights)||heights<=0||x()!=(side<0?minX():maxX()))return false;
    const double top=std::max(double(minY()),floorY()-double(heights)*height_);
    if(floorY()-top<1)return false;
    attach(side,top,true);
    return true;
}

void Placement::attach(int side,double top,bool climbing) {
    const double distance=(floorY()-top)/height_;
    // An intentional climb has a short run-up and stop. A catch starts
    // directly at the pause. Both descend at a pace scaled to the drop.
    wall_={side,top,0,climbing?distance/1.5+.16:0,climbing?.50:.22,
           std::clamp(distance/2.45,.50,2.80)};
    x_=side<0?minX():maxX();
    y_=climbing?floorY():top;
    vx_=vy_=settling_=impact_=0;
}

void Placement::slide(double dt) {
    const double t=wall_.time+=dt;
    const double bottom=floorY(),span=bottom-wall_.top;
    const double up=wall_.ascent;
    if(t<up) {
        // A trapezoidal velocity profile gives the middle steps an even
        // cadence while keeping velocity continuous at the two ends.
        const double ramp=std::min(.16,.5*up),speed=span/(up-ramp);
        const double phase=std::min({t,up-t,ramp});
        vy_=-speed*phase/ramp;
        if(t<ramp)y_=bottom-.5*speed*t*t/ramp;
        else if(up-t<ramp)y_=wall_.top+.5*speed*(up-t)*(up-t)/ramp;
        else y_=bottom-speed*(t-.5*ramp);
        return;
    }
    const double u=std::clamp((t-up-wall_.hold)/wall_.descent,0.,1.);
    // Ease into the slide as the suction gradually lets go. Evaluate
    // position and velocity analytically, including after a long frame.
    y_=wall_.top+span*u*u*(2-u);
    vy_=span*u*(4-3*u)/wall_.descent;
    if(u>=1) {
        y_=bottom;
        impact_=float(vy_/height_);
        vy_=0;
        detach();
    }
}

void Placement::walkTo(int targetX, float speed) {
    if(external_)return;
    if (!crawler_ || !gravity_ || held_ || thrown_ || wall_.side) return;
    if (!(speed > 0) || !std::isfinite(speed)) {
        stopWalk();
        return;
    }
    walkGoal_ = std::clamp(targetX, minX(), maxX());
    // The goal may be revised on every frame. Preserve the current velocity,
    // including when the new goal moves behind a running character.
    walkSpeed_ = walkGoal_ == x_ && vx_ == 0 ? 0 : std::min(speed,20.f)*height_;
}

void Placement::crawl(double dt) {
    const double lo = minX(), hi = maxX();
    if (!walking()) {
        integrate(x_, vx_, lo, hi, dt, 17., 0.);
        return;
    }
    // Velocity control is near critically damped at the destination. Bounded
    // acceleration softens starts and reversals without restarting a tween.
    while (dt > 0) {
        const double step = std::min(dt, 1./120);
        // Ease down to a close-range crawl for the last few body lengths.
        // A long trip can still reach cruising speed across a wide display.
        const double distance=walkGoal_-x_;
        const double u=std::clamp((std::abs(distance)/height_-.65)/5.6,0.,1.);
        const double approach=std::min(walkSpeed_,1.56*height_);
        const double pace=approach+(walkSpeed_-approach)*u*u*(3-2*u);
        const double wanted=std::clamp(6.5*distance,-pace,pace);
        const double old = vx_;
        const double accel = std::max(10.*height_, 7.*std::max(walkSpeed_,std::abs(old)));
        const double change = (wanted-vx_)*(1-std::exp(-28*step));
        vx_ += std::clamp(change, -accel*step, accel*step);
        x_ += .5*(old+vx_)*step;
        if (x_ < lo || x_ > hi) {
            x_ = std::clamp(x_,lo,hi);
            vx_ = 0;
        }
        if (std::abs(walkGoal_-x_) < .08 && std::abs(vx_) < 1.) {
            x_ = walkGoal_;
            vx_ = 0;
            stopWalk();
            break;
        }
        dt -= step;
    }
}

void Placement::rollTo(int targetX) { rollTo(targetX,1.f); }

void Placement::rollTo(int targetX,float tempo) {
    if(external_||crawler_||!grounded()||moving())return;
    const int end=std::clamp(targetX,minX(),maxX());
    if(end==x())return;
    // A short roll never needs to reach cruising speed. Longer journeys
    // have a single cruise interval, regardless of the number of turns.
    if(!std::isfinite(tempo))return;
    const double cruise=std::abs(end-x_)/(3.2*height_*std::clamp(tempo,.65f,1.15f));
    const double ramp=std::clamp(std::sqrt(.24*cruise),.095,.24);
    roll_={x_,double(end),ramp,ramp+std::max(ramp,cruise),0};
    vx_=vy_=impact_=0;
}

void Placement::advanceRoll(double dt) {
    const double t=roll_.elapsed+=dt;
    const double duration=roll_.duration, ramp=roll_.ramp;
    if(t>=duration) {
        x_=roll_.to;
        vx_=0;
        // Keep moving() set while the renderer settles the face upright.
        if(t>=duration+.44)roll_={};
        return;
    }
    const double speed=(roll_.to-roll_.from)/(duration-ramp);
    const double u=std::min({1.,t/ramp,(duration-t)/ramp});
    vx_=speed*u*u*(3-2*u);
    // Analytic integral of the smooth acceleration and braking ramps.
    const double arc=speed*ramp*u*u*u*(1-.5*u);
    if(t<ramp)x_=roll_.from+arc;
    else if(t>duration-ramp)x_=roll_.to-arc;
    else x_=roll_.from+speed*(t-.5*ramp);
}

void Placement::bounce(float direction) {
    if (crawler_ || !gravity_ || held_) return;
    roll_={};
    leapDuration_ = 0;
    if (resumePark_) settle();
    const auto b = bounds(screens_[active_], height_, true, crawler_);
    const double room = b.bottom - b.top;
    const double rise = std::min(.83*room, std::max(.36*room, 4.25*height_));
    flightScale_ = jumpScale;
    vy_ = -jumpScale*std::sqrt(2*acceleration*height_*rise);
    vx_ = std::copysign(jumpScale,direction)*std::clamp(.48*(b.right-b.left), 4.5*height_, 14.*height_);
    impact_ = 0;
}

void Placement::hop(float direction) {
    if (crawler_ || !grounded()) return;
    roll_={};
    leapDuration_ = 0;
    flightScale_=jumpScale;
    vx_=std::copysign(jumpScale,direction)*2.75*height_;
    vy_=-jumpScale*3.15*height_;
}

float Placement::fallAcceleration() const {
    if(external_)return acceleration_;
    return float(acceleration*height_*flightScale_);
}

float Placement::timeToLand() const {
    if (!gravity_ || held_ || grounded()) return 0;
    if (wall_.side) return float(std::max(0.,wall_.ascent+wall_.hold+wall_.descent-wall_.time));
    const auto b = bounds(screens_[active_], height_, true, crawler_);
    const double g = fallAcceleration();
    const double atTop = vy_*vy_ - 2*g*(y_-b.top);
    if (vy_ < 0 && atTop > 0) {
        const double incoming = std::sqrt(atTop), outgoing = .56*incoming;
        return float((-vy_-incoming + std::sqrt(outgoing*outgoing+2*g*(b.bottom-b.top))-outgoing)/g);
    }
    return float((std::sqrt(vy_*vy_+2*g*std::max(0.,b.bottom-y_))-vy_)/g);
}

void Placement::leapTo(int targetX, float riseHeights) {
    if (crawler_ || !gravity_ || held_ || !std::isfinite(riseHeights)) return;
    if (resumePark_) settle();
    const auto b = bounds(screens_[active_], height_, true, crawler_);
    const double rise = std::min(.98*(y_-b.top), height_*std::max(.08,double(riseHeights)));
    if (rise <= 0) return;
    roll_={};
    from_ = x_;
    target_ = std::clamp(double(targetX), b.left, b.right);
    flightScale_ = jumpScale;
    vy_ = -jumpScale*std::sqrt(2*acceleration*height_*rise);
    leapDuration_ = timeToLand();
    elapsed_ = impact_ = 0;
    guide(0);
}

// Normalize the integral of the same drag law as a free throw. The final
// third of the arc progressively brakes, with zero lateral speed on contact.
void Placement::guide(double dt) {
    elapsed_ = std::min(elapsed_+dt, leapDuration_);
    const double span = 1 - std::exp(-airDrag*leapDuration_);
    const double speed = std::exp(-airDrag*elapsed_);
    const double u = (1-speed)/span;
    const double d = target_-from_;
    x_ = from_ + d*u*(4-u*u*u)/3;
    vx_ = d*4*(1-u*u*u)*airDrag*speed/(3*span);
}

void Placement::tick(float dt) {
    if(external_)return;
    impact_ = 0;
    if (held_ || !moving() || !(dt > 0) || !std::isfinite(dt)) return;
    if (roll_.duration>0) { advanceRoll(dt); return; }
    if (resumePark_) settle();
    if (wall_.side) { slide(dt); return; }
    settling_ = std::max(0., settling_ - dt/settleSeconds);
    const auto b = bounds(screens_[active_], height_, gravity_, crawler_);
    if (!gravity_) {
        const double drag = crawler_ ? 17. : 7., elasticity = crawler_ ? 0. : .38;
        integrate(x_, vx_, b.left, b.right, dt, drag, elasticity);
        integrate(y_, vy_, b.top, b.bottom, dt, drag, elasticity);
        return;
    }

    // Split a frame at the exact time of a vertical collision. Keep the
    // unused part of that frame so short bounces survive slow redraws.
    const double g = fallAcceleration();
    const double unit = height_*flightScale_;
    double remaining = dt;
    while (remaining > 0) {
        if (b.bottom <= b.top || (y_ >= b.bottom && vy_ == 0)) {
            y_ = b.bottom;
            vy_ = 0;
            if (crawler_) {
                if (thrown_) { vx_=0; detach(); }
                crawl(remaining);break;
            }
            integrate(x_, vx_, b.left, b.right, remaining, 6., .60, 2*flightScale_);
            if (std::abs(vx_) < .06*unit) vx_ = 0;
            break;
        }
        const double atTop = vy_*vy_ - 2*g*(y_-b.top);
        const bool ceiling = vy_ < 0 && atTop > 0;
        const double speed = std::sqrt(ceiling ? atTop : vy_*vy_ + 2*g*(b.bottom-y_));
        const double hit = std::max(0., ((ceiling ? -speed : speed) - vy_)/g);
        const double t = std::min({remaining, hit, 1./60});
        if (thrown_) {
            // Solve the side collision under the same horizontal drag
            // as Prune. Catch at the actual height reached on that frame.
            if(screenGrip_&&vx_!=0&&!rebounded_) {
                const int side=vx_<0?-1:1;
                const double edge=side<0?b.left:b.right;
                const double fraction=airDrag*(edge-x_)/vx_;
                if(fraction>=0&&fraction<1) {
                    const double when=-std::log1p(-fraction)/airDrag;
                    if(when<=t) {
                        const double y=y_+(vy_+.5*g*when)*when;
                        if(y<=b.bottom-1) {
                            attach(side,std::max(b.top,y),false);
                            slide(remaining-when);
                            return;
                        }
                    }
                }
            }
            integrate(x_,vx_,b.left,b.right,t,airDrag,0.);
        }
        else if (crawler_) integrate(x_, vx_, b.left, b.right, t, 7.5, 0.);
        else if (leapDuration_ > 0) guide(t);
        else integrate(x_, vx_, b.left, b.right, t, airDrag, .78, 2*flightScale_);
        remaining -= t;
        if (t < hit) {
            y_ = std::clamp(y_ + (vy_ + .5*g*t)*t, b.top, b.bottom);
            vy_ += g*t;
        } else if (ceiling) {
            y_ = b.top;
            vy_ = speed*.56;
        } else {
            y_ = b.bottom;
            impact_ = std::max(impact_, float(speed/height_));
            if (crawler_) {
                if(thrown_&&!rebounded_) {
                    // A single soft rebound reaches at most .27 heights.
                    rebounded_=true;
                    vy_=-std::clamp(.24*speed,1.88*unit,3.43*unit);
                    vx_*=.32;
                } else {
                    vy_=0;
                    vx_=thrown_?0:vx_*.38;
                    detach();
                }
                continue;
            }
            const bool guided = leapDuration_ > 0;
            const double rebound = guided ? std::min(speed*.34, 3.65*unit) : speed*.57;
            vy_ = rebound < 1.20*unit ? 0 : -rebound;
            if (guided) {
                x_ = target_;
                vx_ = leapDuration_ = 0;
            } else vx_ *= .79;
        }
    }
    if (!moving()) flightScale_ = 1;
}

} // namespace prune
