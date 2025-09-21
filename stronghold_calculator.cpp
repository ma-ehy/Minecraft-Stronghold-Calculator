#include "stronghold_calculator.h"

std::vector<StrongholdCell> strongholdCells;
std::vector<StrongholdCandidate> strongholdCandidates;

const double VILLAGE_STRONGHOLD_RATE = 0.809;
const double SCATTERED_STRONGHOLD_RATE = 0.191;
const int VILLAGE_GRID_SIZE = 34;
const double VILLAGE_GENERATION_RATE = 0.267;
const int SCATTERED_GRID_SIZE = 200;
const double SCATTERED_GENERATION_RATE = 0.25;
const int SCATTERED_MIN_CHUNK = 50;
const int SCATTERED_MAX_CHUNK = 150;
const double EYE_FLIGHT_DISTANCE = 12.0;
const double STRONGHOLD_TARGET_X = 2.0;
const double STRONGHOLD_TARGET_Z = 2.0;
const double PIXELS_PER_BLOCK = 16.0;
const double FACING_DISTANCE = 0.3;
const double PRECISION_ERROR_FACTOR = 0.2;

const double MOVEMENT_DISTANCE_TOLERANCE = 150.0;
const double CELL_IDENTIFICATION_TOLERANCE = 300.0;

static std::map<int, double> villageStrongholdDistanceProbs = {
    {500, 0.0315}, {600, 0.0768}, {800, 0.2046}, {900, 0.1898}, {1000, 0.1713},
    {1100, 0.1445}, {1200, 0.1103}, {1300, 0.1360}, {1400, 0.1367}, {1500, 0.1474},
    {1700, 0.0703}, {1800, 0.0642}, {1900, 0.0732}, {2100, 0.0708}, {2200, 0.0517},
    {2300, 0.0450}, {2400, 0.0351}, {2500, 0.0592}, {2600, 0.0458}, {2700, 0.0417},
    {2800, 0.0310}, {3000, 0.0205}, {3100, 0.0203}, {3200, 0.0227}
};

static std::map<int, double> scatteredStrongholdDistanceProbs = {
    {1000, 0.0142}, {1200, 0.0298}, {1400, 0.0445}, {1600, 0.0578}, {1800, 0.0694},
    {2000, 0.0798}, {2200, 0.0889}, {2400, 0.0967}, {2600, 0.1032}, {2800, 0.1085},
    {3000, 0.1127}, {3200, 0.1158}, {3400, 0.1179}, {3600, 0.1189}, {3800, 0.1189}
};

double calculateMeasurementError(double alignError) {
    return std::atan(alignError / EYE_FLIGHT_DISTANCE / PIXELS_PER_BLOCK);
}

double calculateCoordPrecisionError(double distance) {
    if (distance <= 0) return 0.1;
    return std::atan(0.01 * std::sqrt(2.0) / distance) * PRECISION_ERROR_FACTOR;
}

double calculateFacingPrecisionError(double pixelError) {
    return std::atan(pixelError / PIXELS_PER_BLOCK / FACING_DISTANCE);
}

double calculateCombinedError(double measurementError, double precisionError) {
    return std::sqrt(measurementError * measurementError + precisionError * precisionError);
}

double gaussianProbability(double x, double mean, double stdDev) {
    if (stdDev <= 0) return 0.0;
    double exponent = -0.5 * std::pow((x - mean) / stdDev, 2);
    return std::exp(exponent) / (stdDev * std::sqrt(2.0 * M_PI));
}

std::pair<double, double> calculateEyeHoverPosition(double x1, double z1, double x2, double z2) {
    double a = x1 + 0.5;
    double b = z1 + 0.5;

    if (std::abs(x2 - x1) < 0.001) {
        return { a, b + (z2 > z1 ? EYE_FLIGHT_DISTANCE : -EYE_FLIGHT_DISTANCE) };
    }

    double slope = (z2 - z1) / (x2 - x1);

    double A = 1 + slope * slope;
    double B = 2 * slope * (z1 - b - slope * x1) - 2 * a;
    double C = (z1 - b - slope * x1) * (z1 - b - slope * x1) + a * a - 144;

    double discriminant = B * B - 4 * A * C;
    if (discriminant < 0) {
        double angle = std::atan2(x2 - x1, z1 - z2);
        return { a + EYE_FLIGHT_DISTANCE * std::sin(angle),
                b + EYE_FLIGHT_DISTANCE * std::cos(angle) };
    }

    double x_int1 = (-B + std::sqrt(discriminant)) / (2 * A);
    double x_int2 = (-B - std::sqrt(discriminant)) / (2 * A);
    double z_int1 = z1 + slope * (x_int1 - x1);
    double z_int2 = z1 + slope * (x_int2 - x1);

    double dot1 = (x_int1 - a) * (x2 - x1) + (z_int1 - b) * (z2 - z1);
    double dot2 = (x_int2 - a) * (x2 - x1) + (z_int2 - b) * (z2 - z1);

    return (dot1 > dot2) ? std::make_pair(x_int1, z_int1) : std::make_pair(x_int2, z_int2);
}

void generateStrongholdCells() {
    strongholdCells.clear();
    strongholdCells.reserve(8000);

    for (int gridX = -15; gridX <= 15; gridX++) {
        for (int gridZ = -15; gridZ <= 15; gridZ++) {
            int baseChunkX = gridX * VILLAGE_GRID_SIZE;
            int baseChunkZ = gridZ * VILLAGE_GRID_SIZE;

            for (int chunkX = 0; chunkX < 28; chunkX += 3) {
                for (int chunkZ = 0; chunkZ < 28; chunkZ += 3) {
                    int absoluteChunkX = baseChunkX + chunkX;
                    int absoluteChunkZ = baseChunkZ + chunkZ;

                    double blockX = absoluteChunkX * 16.0;
                    double blockZ = absoluteChunkZ * 16.0;
                    double centerX = blockX + 8.0;
                    double centerZ = blockZ + 8.0;

                    double distanceFromOrigin = std::sqrt(centerX * centerX + centerZ * centerZ);

                    if (distanceFromOrigin >= 512.0 && distanceFromOrigin < 3500.0) {
                        int closestDistance = 500;
                        double minDiff = std::abs(500.0 - distanceFromOrigin);

                        for (const auto& pair : villageStrongholdDistanceProbs) {
                            double diff = std::abs(pair.first - distanceFromOrigin);
                            if (diff < minDiff) {
                                minDiff = diff;
                                closestDistance = pair.first;
                            }
                        }

                        StrongholdCell cell;
                        cell.centerX = centerX;
                        cell.centerZ = centerZ;
                        cell.xMin = blockX;
                        cell.xMax = blockX + 16.0;
                        cell.zMin = blockZ;
                        cell.zMax = blockZ + 16.0;
                        cell.prob = villageStrongholdDistanceProbs[closestDistance] * VILLAGE_STRONGHOLD_RATE * VILLAGE_GENERATION_RATE;
                        cell.distance = distanceFromOrigin;
                        cell.distanceRange = closestDistance;
                        cell.isVillageStronghold = true;

                        strongholdCells.push_back(cell);
                    }
                }
            }
        }
    }

    for (int gridX = -8; gridX <= 8; gridX++) {
        for (int gridZ = -8; gridZ <= 8; gridZ++) {
            int baseChunkX = gridX * SCATTERED_GRID_SIZE;
            int baseChunkZ = gridZ * SCATTERED_GRID_SIZE;

            for (int chunkX = SCATTERED_MIN_CHUNK; chunkX <= SCATTERED_MAX_CHUNK; chunkX += 15) {
                for (int chunkZ = SCATTERED_MIN_CHUNK; chunkZ <= SCATTERED_MAX_CHUNK; chunkZ += 15) {
                    int absoluteChunkX = baseChunkX + chunkX;
                    int absoluteChunkZ = baseChunkZ + chunkZ;

                    double blockX = absoluteChunkX * 16.0;
                    double blockZ = absoluteChunkZ * 16.0;
                    double centerX = blockX + 8.0;
                    double centerZ = blockZ + 8.0;

                    double distanceFromOrigin = std::sqrt(centerX * centerX + centerZ * centerZ);

                    if (distanceFromOrigin >= 512.0 && distanceFromOrigin < 3500.0) {
                        int closestDistance = 1000;
                        double minDiff = std::abs(1000.0 - distanceFromOrigin);

                        for (const auto& pair : scatteredStrongholdDistanceProbs) {
                            double diff = std::abs(pair.first - distanceFromOrigin);
                            if (diff < minDiff) {
                                minDiff = diff;
                                closestDistance = pair.first;
                            }
                        }

                        StrongholdCell cell;
                        cell.centerX = centerX;
                        cell.centerZ = centerZ;
                        cell.xMin = blockX;
                        cell.xMax = blockX + 16.0;
                        cell.zMin = blockZ;
                        cell.zMax = blockZ + 16.0;
                        cell.prob = scatteredStrongholdDistanceProbs[closestDistance] * SCATTERED_STRONGHOLD_RATE * SCATTERED_GENERATION_RATE;
                        cell.distance = distanceFromOrigin;
                        cell.distanceRange = closestDistance;
                        cell.isVillageStronghold = false;

                        strongholdCells.push_back(cell);
                    }
                }
            }
        }
    }
}

std::vector<const StrongholdCell*> filterCellsByCalculatedDistance(double calculatedDistance, double tolerance = CELL_IDENTIFICATION_TOLERANCE) {
    std::vector<const StrongholdCell*> filteredCells;

    for (const auto& cell : strongholdCells) {
        double strongholdX = cell.xMin + STRONGHOLD_TARGET_X;
        double strongholdZ = cell.zMin + STRONGHOLD_TARGET_Z;

        double throwX = appState.coord2.x + 0.5;
        double throwZ = appState.coord2.z + 0.5;

        double cellDistance = std::sqrt(
            std::pow(strongholdX - throwX, 2) +
            std::pow(strongholdZ - throwZ, 2)
        );

        if (std::abs(cellDistance - calculatedDistance) <= tolerance) {
            filteredCells.push_back(&cell);
        }
    }

    return filteredCells;
}

void calculateStrongholdLocationWithDistance(double playerX, double playerZ, double eyeAngle, double targetDistance) {
    strongholdCandidates.clear();
    appState.distanceValidationFailed = false;
    appState.validationErrorMessage = L"";

    double eyeStartX = playerX + 0.5;
    double eyeStartZ = playerZ + 0.5;

    bool hasMovementDistance = appState.hasCalculatedDistance && appState.calculatedDistance > 0;
    bool hasMovementData = appState.distanceMoved > 0 && appState.capturePhase >= 2;

    std::vector<const StrongholdCell*> candidateCells;
    if (hasMovementDistance) {
        candidateCells = filterCellsByCalculatedDistance(appState.calculatedDistance, CELL_IDENTIFICATION_TOLERANCE);

        if (candidateCells.empty()) {
            candidateCells = filterCellsByCalculatedDistance(appState.calculatedDistance, CELL_IDENTIFICATION_TOLERANCE * 2);
        }

        if (candidateCells.empty()) {
            for (const auto& cell : strongholdCells) {
                candidateCells.push_back(&cell);
            }
            appState.distanceValidationFailed = true;
            appState.validationErrorMessage = L"No strongholds found at calculated distance - using all candidates";
        }
    }
    else {
        for (const auto& cell : strongholdCells) {
            candidateCells.push_back(&cell);
        }
        if (!hasMovementData) {
            appState.distanceValidationFailed = true;
            appState.validationErrorMessage = L"No movement data available - accuracy reduced";
        }
    }

    double measurementError = calculateMeasurementError(0.5);
    double precisionError = 0.0;

    if (hasMovementData) {
        precisionError = calculateCoordPrecisionError(std::max(appState.distanceMoved, 5.0));
    }
    else {
        precisionError = calculateCoordPrecisionError(1000.0);
    }

    double combinedError = calculateCombinedError(measurementError, precisionError);
    double combinedErrorDegrees = combinedError * 180.0 / M_PI;

    std::map<const StrongholdCell*, double> cellProbabilities;

    for (const auto* cell : candidateCells) {
        double targetX = cell->xMin + STRONGHOLD_TARGET_X;
        double targetZ = cell->zMin + STRONGHOLD_TARGET_Z;

        double deltaX = targetX - eyeStartX;
        double deltaZ = targetZ - eyeStartZ;
        double expectedAngle = std::atan2(deltaX, -deltaZ) * 180.0 / M_PI;

        double angleDiff = eyeAngle - expectedAngle;
        while (angleDiff > 180.0) angleDiff -= 360.0;
        while (angleDiff < -180.0) angleDiff += 360.0;

        double likelihood = gaussianProbability(angleDiff, 0.0, combinedErrorDegrees);

        double distanceBonus = 1.0;
        if (hasMovementDistance) {
            double strongholdDistance = std::sqrt(
                std::pow(targetX - eyeStartX, 2) + std::pow(targetZ - eyeStartZ, 2)
            );
            double distanceDiff = std::abs(strongholdDistance - appState.calculatedDistance);

            if (distanceDiff <= MOVEMENT_DISTANCE_TOLERANCE) {
                distanceBonus = 3.0;
            }
            else if (distanceDiff <= MOVEMENT_DISTANCE_TOLERANCE * 2) {
                distanceBonus = 1.8;
            }
            else {
                distanceBonus = 0.3;
            }
        }
        else if (hasMovementData) {
            distanceBonus = 1.2;
        }

        double posteriorProb = cell->prob * likelihood * distanceBonus;

        if (posteriorProb > 1e-12) {
            cellProbabilities[cell] = posteriorProb;
        }
    }

    double totalProb = 0.0;
    for (const auto& pair : cellProbabilities) {
        totalProb += pair.second;
    }

    if (totalProb > 0) {
        for (const auto& pair : cellProbabilities) {
            const StrongholdCell* cell = pair.first;
            double normalizedProb = pair.second / totalProb;

            double strongholdX = cell->xMin + STRONGHOLD_TARGET_X;
            double strongholdZ = cell->zMin + STRONGHOLD_TARGET_Z;
            double distanceToStronghold = std::sqrt(
                std::pow(strongholdX - playerX, 2) + std::pow(strongholdZ - playerZ, 2)
            );

            StrongholdCandidate candidate;
            candidate.projectionX = (int)std::round(strongholdX);
            candidate.projectionZ = (int)std::round(strongholdZ);
            candidate.netherX = (int)std::round(strongholdX / 8.0);
            candidate.netherZ = (int)std::round(strongholdZ / 8.0);
            candidate.cellCenterX = cell->centerX;
            candidate.cellCenterZ = cell->centerZ;
            candidate.rawProb = pair.second;
            candidate.conditionalProb = normalizedProb;
            candidate.distance = (int)std::round(distanceToStronghold);
            candidate.distanceFromOrigin = (int)std::round(cell->distance);
            candidate.distanceRange = cell->distanceRange;

            std::wstringstream ss;
            if (cell->isVillageStronghold) {
                ss << L"Village Stronghold - Chunk (" << (int)(cell->xMin / 16) << L", " << (int)(cell->zMin / 16) << L")";
            }
            else {
                ss << L"Scattered Stronghold - Chunk (" << (int)(cell->xMin / 16) << L", " << (int)(cell->zMin / 16) << L")";
            }

            if (hasMovementDistance && hasMovementData) {
                ss << L" [Movement + Distance]";
            }
            else if (hasMovementData) {
                ss << L" [Movement-based]";
            }
            else {
                ss << L" [Single-point]";
            }

            candidate.bounds = ss.str();

            strongholdCandidates.push_back(candidate);
        }
    }

    std::sort(strongholdCandidates.begin(), strongholdCandidates.end(),
        [](const StrongholdCandidate& a, const StrongholdCandidate& b) {
            return a.conditionalProb > b.conditionalProb;
        });

    if (strongholdCandidates.size() > 0) {
        double topProbability = strongholdCandidates[0].conditionalProb;

        if (hasMovementDistance && hasMovementData) {
            if (topProbability > 0.8) {
                appState.validationErrorMessage = L"High confidence: Movement-based triangulation successful";
            }
            else if (topProbability > 0.5) {
                appState.validationErrorMessage = L"Good confidence: Multiple viable candidates";
            }
            else {
                appState.validationErrorMessage = L"Moderate confidence: Consider additional measurements";
            }
        }
        else if (hasMovementData) {
            if (candidateCells.size() <= 5) {
                appState.validationErrorMessage = L"Movement data available, distance calculation failed";
            }
            else {
                appState.validationErrorMessage = L"Using movement data for angle estimation";
            }
        }
        else {
            appState.validationErrorMessage = L"Single-point calculation - lower precision";
        }
    }
    else {
        appState.distanceValidationFailed = true;
        appState.validationErrorMessage = L"No strongholds found - check angle and distance";
    }
}
