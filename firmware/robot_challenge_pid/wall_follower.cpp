#include "wall_follower.h"
#include "config.h"
#include "robot_state.h"
#include "motor_driver.h"

void resetWallPID() {
  errorWall = prevErrWall = pWall = iWall = dWall = pidWallOut = 0.0f;
  wallPidFirst = true;
  pwmWallL = pwmWallR = 0.0f;
}

void jalankanWallPID(float dt) {
  if (dt <= 0.0f || dt > 0.1f) dt = 0.025f;

  if (distKiri < 7.5f) {
    int spdL = min(195, wallSpeed + 18);
    int spdR = max(PWM_MIN_GERAK, (int)(wallSpeed * 0.58f));
    setMotorWallHalus(spdL, spdR, 22.0f);
    iWall = 0.0f;
    return;
  }

  errorWall = distKiri - setpointWall;
  if (fabs(errorWall) < 0.5f) errorWall = 0.0f;
  errorWall = constrain(errorWall, -6.0f, 6.0f);

  if (wallPidFirst) {
    prevErrWall  = errorWall;
    wallPidFirst = false;
  }

  pWall = KpWall * errorWall;
  iWall = constrain(iWall + KiWall * errorWall * dt, -15.0f, 15.0f);
  dWall = KdWall * (errorWall - prevErrWall) / dt;
  prevErrWall = errorWall;

  pidWallOut = constrain(pWall + iWall + dWall, -22.0f, 22.0f);
  setMotorWallHalus((int)(wallSpeed - pidWallOut), (int)(wallSpeed + pidWallOut), 12.0f);
}
