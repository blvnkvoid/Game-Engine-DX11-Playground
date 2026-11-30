#include "PlanarCollision.h"

#include <vector>

namespace
{
constexpr btScalar kWallNormalThreshold = 0.50f;
constexpr btScalar kMinimumObstacleHeight = 0.30f;
constexpr btScalar kRestitution = 0.05f;
constexpr btScalar kWallFriction = 0.20f;
constexpr btScalar kWallScrapeDrag = 0.25f;
constexpr btScalar kPenetrationSlop = 0.005f;
constexpr btScalar kCorrectionPercent = 0.80f;
constexpr btScalar kMaximumCorrection = 0.20f;
constexpr btScalar kMinimumDenominator = 1.0e-8f;
constexpr btScalar kHighSpeedWallFriction = 0.80f;
constexpr btScalar kHighSpeedWallScrapeDrag = 3.00f;
constexpr btScalar kWallBlendStart = 60.0f / 3.6f;
constexpr btScalar kWallBlendEnd = 200.0f / 3.6f;
constexpr btScalar kWallYawDamping = 8.0f;
constexpr btScalar kWallYawResponse = 0.10f;

struct WallContact
{
    btVector3 normal;
    btVector3 point;
    btScalar penetration;
};

constexpr btScalar kNormalMergeThreshold = 0.95f;
constexpr btScalar kContactMergeDistance = 0.50f;

void SmoothWallContacts(std::vector<WallContact> &contacts)
{
    struct ContactGroup
    {
        btVector3 normalSum;
        btVector3 pointSum;
        btScalar maxPenetration;
        int count;
    };

    std::vector<ContactGroup> groups;

    for (const WallContact &contact : contacts)
    {
        bool merged = false;

        for (ContactGroup &group : groups)
        {
            const btVector3 averageNormal =
                group.normalSum.normalized();

            const btVector3 averagePoint =
                group.pointSum / btScalar(group.count);

            if (averageNormal.dot(contact.normal) < kNormalMergeThreshold)
                continue;

            if ((averagePoint - contact.point).length2() >
                kContactMergeDistance * kContactMergeDistance)
                continue;

            group.normalSum += contact.normal;
            group.pointSum += contact.point;
            group.maxPenetration =
                btMax(group.maxPenetration, contact.penetration);
            ++group.count;

            merged = true;
            break;
        }

        if (!merged)
        {
            groups.push_back({contact.normal,
                              contact.point,
                              contact.penetration,
                              1});
        }
    }

    contacts.clear();
    contacts.reserve(groups.size());

    for (const ContactGroup &group : groups)
    {
        WallContact contact;
        contact.normal = group.normalSum.normalized();
        contact.point = group.pointSum / btScalar(group.count);
        contact.penetration = group.maxPenetration;

        contacts.push_back(contact);
    }
}

struct WheelContactCallback : btCollisionWorld::ContactResultCallback
{
    const btCollisionObject *car;
    const btCollisionObject *wheel;
    btVector3 wheelCenter;
    btScalar groundHeight;
    std::vector<WallContact> &contacts;

    WheelContactCallback(
        const btCollisionObject *carBody,
        const btCollisionObject *wheelObject,
        const btVector3 &center,
        btScalar groundY,
        std::vector<WallContact> &output)
        : car(carBody),
          wheel(wheelObject),
          wheelCenter(center),
          groundHeight(groundY),
          contacts(output)
    {
        m_collisionFilterGroup = btBroadphaseProxy::DefaultFilter;
        m_collisionFilterMask = btBroadphaseProxy::AllFilter;
    }

    bool needsCollision(btBroadphaseProxy *proxy) const override
    {
        if (proxy->m_clientObject == car)
            return false;

        return btCollisionWorld::ContactResultCallback::needsCollision(proxy);
    }

    btScalar addSingleResult(
        btManifoldPoint &cp,
        const btCollisionObjectWrapper *colObj0Wrap,
        int partId0,
        int index0,
        const btCollisionObjectWrapper *colObj1Wrap,
        int partId1,
        int index1) override
    {
        (void)partId0;
        (void)index0;
        (void)partId1;
        (void)index1;

        if (cp.getDistance() > 0.0f)
            return 0.0f;

        const bool wheelIsA =
            colObj0Wrap->getCollisionObject() == wheel;
        const bool wheelIsB =
            colObj1Wrap->getCollisionObject() == wheel;

        if (!wheelIsA && !wheelIsB)
            return 0.0f;

        // Use the obstacle-side contact point for clearance filtering.
        const btVector3 obstaclePoint = wheelIsA
                                            ? cp.getPositionWorldOnB()
                                            : cp.getPositionWorldOnA();

        // Approximate clearance test, NOT a measurement of
        // the full obstacle's height above the road.
        if (obstaclePoint.y() - groundHeight < kMinimumObstacleHeight)
            return 0.0f;

        // Bullet normalOnB points from B toward A.
        // Orient it toward the virtual wheel.
        btVector3 normal = cp.m_normalWorldOnB;
        if (wheelIsB)
            normal = -normal;

        // Leave road-like slopes to the suspension.
        if (btFabs(normal.y()) >= kWallNormalThreshold)
            return 0.0f;

        normal.setY(0.0f);
        if (normal.length2() < SIMD_EPSILON)
            return 0.0f;
        normal.normalize();

        WallContact contact;
        contact.normal = normal;
        contact.point = wheelCenter;
        contact.penetration =
            btMax(btScalar(0.0f), -cp.getDistance());
        contacts.push_back(contact);
        return 0.0f;
    }
};
} // namespace

void PlanarCollisionWorld::SetPlanarVehicle(btRigidBody *vehicle)
{
    m_planarVehicle = vehicle;
    for (WheelGuard &guard : m_wheelGuards)
        guard.active = false;
}

void PlanarCollisionWorld::SetWheelGuard(
    int index,
    const btVector3 &center,
    btScalar radius,
    btScalar groundHeight)
{
    if (index < 0 || index >= 4)
        return;

    WheelGuard &guard = m_wheelGuards[index];
    guard.center = center;
    guard.radius = btMax(btScalar(0.0f), radius);
    guard.groundHeight = groundHeight;
    guard.active = guard.radius > 0.0f;
}

void PlanarCollisionWorld::solveConstraints(btContactSolverInfo &solverInfo)
{
    std::vector<WallContact> wallContacts;
    btDispatcher *dispatcher = getDispatcher();

    // Collect steep chassis contacts and remove them from
    // Bullet's ordinary 3D contact solver.
    for (int i = 0; i < dispatcher->getNumManifolds(); ++i)
    {
        btPersistentManifold *manifold =
            dispatcher->getManifoldByIndexInternal(i);

        const bool carIsA = manifold->getBody0() == m_planarVehicle;
        const bool carIsB = manifold->getBody1() == m_planarVehicle;

        if (!m_planarVehicle || (!carIsA && !carIsB))
            continue;

        for (int j = manifold->getNumContacts() - 1; j >= 0; --j)
        {
            const btManifoldPoint &contact = manifold->getContactPoint(j);
            btVector3 normal = contact.m_normalWorldOnB;
            if (carIsB)
                normal = -normal;

            if (btFabs(normal.y()) >= kWallNormalThreshold)
                continue;

            normal.setY(0.0f);
            if (normal.length2() < SIMD_EPSILON)
                continue;
            normal.normalize();

            WallContact wallContact;
            wallContact.normal = normal;
            wallContact.point = carIsA
                                    ? contact.getPositionWorldOnA()
                                    : contact.getPositionWorldOnB();
            wallContact.penetration =
                btMax(btScalar(0.0f), -contact.getDistance());

            if (contact.getDistance() <= 0.0f)
                wallContacts.push_back(wallContact);

            // Also remove separated contacts, as in the working version.
            manifold->removeContactPoint(j);
        }
    }

    // Preserve Bullet's ordinary 3D road-contact handling.
    btDiscreteDynamicsWorld::solveConstraints(solverInfo);

    if (!m_planarVehicle)
        return;

    // Query-only wheel spheres: never inserted as rigid bodies.
    for (const WheelGuard &guard : m_wheelGuards)
    {
        if (true)
            continue;

        btSphereShape sphere(guard.radius);
        btCollisionObject wheelObject;
        wheelObject.setCollisionShape(&sphere);

        btTransform wheelTransform;
        wheelTransform.setIdentity();
        wheelTransform.setOrigin(guard.center);
        wheelObject.setWorldTransform(wheelTransform);

        WheelContactCallback callback(
            m_planarVehicle,
            &wheelObject,
            guard.center,
            guard.groundHeight,
            wallContacts);

        contactTest(&wheelObject, callback);
    }

    if (wallContacts.empty())
        return;

    SmoothWallContacts(wallContacts);
    btRigidBody *car = m_planarVehicle;
    const btScalar inverseMass = car->getInvMass();
    if (inverseMass <= 0.0f)
        return;

    const btMatrix3x3 inverseInertia = car->getInvInertiaTensorWorld();
    const btVector3 up(0, 1, 0);
    const btScalar inverseYawInertia =
        up.dot(inverseInertia * up);

    btVector3 velocity = car->getLinearVelocity();
    const btScalar horizontalSpeed =
        btSqrt(velocity.x() * velocity.x() +
               velocity.z() * velocity.z());

    const btScalar speedBlend = btClamped(
        (horizontalSpeed - kWallBlendStart) /
            (kWallBlendEnd - kWallBlendStart),
        btScalar(0.0f),
        btScalar(1.0f));

    const btScalar wallFriction =
        kWallFriction +
        (kHighSpeedWallFriction - kWallFriction) * speedBlend;

    const btScalar wallScrapeDrag =
        kWallScrapeDrag +
        (kHighSpeedWallScrapeDrag - kWallScrapeDrag) * speedBlend;
    btVector3 angularVelocity = car->getAngularVelocity();
    const btVector3 center = car->getCenterOfMassPosition();
    btVector3 totalCorrection(0, 0, 0);

    for (const WallContact &contact : wallContacts)
    {
        const btVector3 &n = contact.normal;
        btVector3 r = contact.point - center;
        r.setY(0.0f);

        const btVector3 yawVelocity =
            btVector3(0, angularVelocity.y(), 0).cross(r);
        const btVector3 contactVelocity = velocity + yawVelocity;
        const btScalar normalSpeed = contactVelocity.dot(n);

        btScalar normalImpulseMagnitude = 0.0f;

        // Keep the existing normal collision response.
        if (normalSpeed < 0.0f)
        {
            const btScalar yawLever = r.cross(n).y();
            const btScalar denominator =
                inverseMass +
                yawLever * yawLever * inverseYawInertia;

            if (denominator > kMinimumDenominator)
            {
                const btScalar impulseMagnitude =
                    -(1.0f + kRestitution) * normalSpeed / denominator;

                normalImpulseMagnitude = impulseMagnitude;
                const btVector3 impulse = n * impulseMagnitude;
                velocity += impulse * inverseMass;
                angularVelocity.setY(
                    angularVelocity.y() +
                    yawLever * impulseMagnitude *
                        inverseYawInertia * kWallYawResponse);
            }
        }

        const btVector3 tangent(-n.z(), 0.0f, n.x());
        const btScalar tangentLever = r.cross(tangent).y();
        const btScalar tangentDenominator =
            inverseMass +
            tangentLever * tangentLever * inverseYawInertia;

        if (tangentDenominator > kMinimumDenominator)
        {
            // Impact friction: limited by the normal impulse.
            const btVector3 updatedContactVelocity =
                velocity +
                btVector3(0, angularVelocity.y(), 0).cross(r);
            const btScalar tangentSpeed =
                updatedContactVelocity.dot(tangent);
            const btScalar desiredFrictionImpulse =
                -tangentSpeed / tangentDenominator;
            const btScalar frictionLimit =
                wallFriction * normalImpulseMagnitude;
            const btScalar frictionImpulse =
                btMax(-frictionLimit,
                      btMin(desiredFrictionImpulse, frictionLimit));

            velocity += tangent * frictionImpulse * inverseMass;
            angularVelocity.setY(
                angularVelocity.y() +
                tangentLever * frictionImpulse *
                    inverseYawInertia * kWallYawResponse);

            // Arcade-style sustained scrape drag, independent of
            // instantaneous normal approach speed.
            const btVector3 scrapeContactVelocity =
                velocity +
                btVector3(0, angularVelocity.y(), 0).cross(r);
            const btScalar scrapeSpeed =
                scrapeContactVelocity.dot(tangent);
            const btScalar dt = solverInfo.m_timeStep;
            const btScalar speedReduction =
                scrapeSpeed *
                btMin(btScalar(1.0f), wallScrapeDrag * dt);
            const btScalar scrapeImpulse =
                -speedReduction / tangentDenominator;

            velocity += tangent * scrapeImpulse * inverseMass;
            angularVelocity.setY(
                angularVelocity.y() +
                tangentLever * scrapeImpulse *
                    inverseYawInertia * kWallYawResponse);
        }

        // Preserve the existing horizontal positional correction.
        const btScalar depth =
            btMax(btScalar(0.0f),
                  contact.penetration - kPenetrationSlop);
        if (depth > 0.0f)
        {
            const btScalar correction =
                btMin(depth * kCorrectionPercent, kMaximumCorrection);
            totalCorrection += n * correction;
        }
    }



    // Only X/Z and yaw were changed by our planar impulses.
    car->setLinearVelocity(velocity);
    car->setAngularVelocity(angularVelocity);

    if (totalCorrection.length2() > SIMD_EPSILON)
    {
        if (totalCorrection.length() > kMaximumCorrection)
        {
            totalCorrection.normalize();
            totalCorrection *= kMaximumCorrection;
        }

        btTransform transform = car->getWorldTransform();
        transform.setOrigin(transform.getOrigin() + totalCorrection);
        car->setWorldTransform(transform);

        if (car->getMotionState())
            car->getMotionState()->setWorldTransform(transform);
    }
}
