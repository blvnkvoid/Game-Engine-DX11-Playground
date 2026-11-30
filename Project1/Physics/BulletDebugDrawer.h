#pragma once

#include <bullet/btBulletDynamicsCommon.h>
#include <vector>

struct DebugLine
{
    btVector3 from;
    btVector3 to;
    btVector3 color;
};

class BulletDebugDrawer : public btIDebugDraw
{
  public:
    std::vector<DebugLine> lines;

    int debugMode = DBG_DrawWireframe;

    void drawLine(
        const btVector3 &from,
        const btVector3 &to,
        const btVector3 &color) override
    {
        lines.push_back({from, to, color});
    }

    void drawContactPoint(
        const btVector3 &point,
        const btVector3 &normal,
        btScalar distance,
        int lifeTime,
        const btVector3 &color) override
    {
    }

    void reportErrorWarning(
        const char *warningString) override
    {
    }

    void draw3dText(
        const btVector3 &location,
        const char *textString) override
    {
    }

    void setDebugMode(int mode) override
    {
        debugMode = mode;
    }

    int getDebugMode() const override
    {
        return debugMode;
    }
};
