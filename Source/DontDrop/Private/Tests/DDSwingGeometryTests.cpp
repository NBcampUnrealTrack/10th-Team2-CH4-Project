#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/SwingGeometry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDSwingGeometryTest, "DontDrop.Combat.SwingSector",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDSwingGeometryTest::RunTest(const FString& Parameters)
{
    auto Point = [](float Angle, float Distance = 100.f) { return FRotator(0, Angle, 0).RotateVector(FVector(Distance, 0, 0)); };
    auto Hit = [&](float Angle, float Arc, float From = 0.f, float To = 1.f)
    { return DDCombat::IsInSweptSector(Point(Angle), 0, 140, Arc, From, To); };
    TestTrue(TEXT("Light left boundary"), Hit(-45,90));
    TestTrue(TEXT("Light right boundary"), Hit(45,90));
    TestFalse(TEXT("Light excludes 46 degrees"), Hit(46,90));
    TestTrue(TEXT("Heavy includes 59 degrees"), Hit(59,120));
    TestTrue(TEXT("Heavy left boundary"), Hit(-60,120));
    TestFalse(TEXT("Heavy excludes 61 degrees"), Hit(61,120));
    TestFalse(TEXT("Both exclude rear"), Hit(180,120));
    TestFalse(TEXT("Right side not hit before sweep arrives"), Hit(30,90,0,0.5f));
    TestTrue(TEXT("Right side hit by latter half"), Hit(30,90,0.5f,1));
    TestFalse(TEXT("Already swept side not hit again"), Hit(-30,90,0.5f,1));
    TestTrue(TEXT("Large frame interval covers entire arc"), Hit(30,90,0,1));
    TestTrue(TEXT("Facing yaw rotates sector"), DDCombat::IsInSweptSector(Point(130),90,140,90,0,1));
    TestTrue(TEXT("Yaw wraparound"), DDCombat::IsInSweptSector(Point(-179),179,140,90,0,1));
    TestFalse(TEXT("Beyond range"), DDCombat::IsInSweptSector(Point(0,141),0,140,90,0,1));
    TestEqual(TEXT("Windup has no sweep progress"), DDCombat::SwingProgress(0.1,0.15f,0.12f),0.f);
    TestEqual(TEXT("Late frame reaches last edge"), DDCombat::SwingProgress(0.5,0.15f,0.12f),1.f);
    return true;
}
#endif
