#include "StrongholdCalculator.h"
#include <random>

void StrongholdCalculator::initializeDistanceProbabilities() {
    distanceProbabilities = {
        {500, 0.0262}, {600, 0.0639}, {800, 0.1705}, {900, 0.1582}, {1000, 0.1427},
        {1100, 0.1204}, {1200, 0.0919}, {1300, 0.1133}, {1400, 0.1139}, {1500, 0.1228},
        {1700, 0.0586}, {1800, 0.0535}, {1900, 0.0610}, {2100, 0.0590}, {2200, 0.0431},
        {2300, 0.0375}, {2400, 0.0292}, {2500, 0.0493}, {2600, 0.0382}, {2700, 0.0347},
        {2800, 0.0258}, {3000, 0.0171}, {3100, 0.0169}, {3200, 0.0189}
    };
}

void StrongholdCalculator::generateStrongholdCells() {
    strongholdCells.clear();
    int cellSize = 272;
    int gap = 160;
    int totalStep = cellSize + gap;

    for (int xIndex = -15; xIndex <= 15; xIndex++) {
        for (int zIndex = -15; zIndex <= 15; zIndex++) {
            double xMin, xMax, zMin, zMax;

            if (xIndex >= 0) {
                xMin = xIndex * totalStep;
                xMax = xMin + cellSize;
            }
            else {
                xMax = xIndex * totalStep - gap;
                xMin = xMax - cellSize;
            }

            if (zIndex >= 0) {
                zMin = zIndex * totalStep;
                zMax = zMin + cellSize;
            }
            else {
                zMax = zIndex * totalStep - gap;
                zMin = zMax - cellSize;
            }

            double centerX = (xMin + xMax) / 2.0;
            double centerZ = (zMin + zMax) / 2.0;
            double distanceFromOrigin = sqrt(centerX * centerX + centerZ * centerZ);

            if (distanceFromOrigin >= 512) {
                int closestDistance = 500;
                double minDiff = abs(500 - (int)distanceFromOrigin);

                for (auto& pair : distanceProbabilities) {
                    double diff = abs(pair.first - (int)distanceFromOrigin);
                    if (diff < minDiff) {
                        minDiff = diff;
                        closestDistance = pair.first;
                    }
                }

                StrongholdCell cell;
                cell.centerX = centerX;
                cell.centerZ = centerZ;
                cell.xMin = xMin;
                cell.xMax = xMax;
                cell.zMin = zMin;
                cell.zMax = zMax;
                cell.prob = distanceProbabilities[closestDistance];
                cell.distance = distanceFromOrigin;
                cell.distanceRange = closestDistance;

                strongholdCells.push_back(cell);
            }
        }
    }
}

ChunkCandidate StrongholdCalculator::findBestChunkInCell(const StrongholdCell& cell,
    double rayX, double rayZ,
    double directionX, double directionZ,
    double standardDeviation) {
    vector<ChunkCandidate> chunkCandidates;

    int cellXMin = (int)floor(cell.xMin / 16);
    int cellXMax = (int)floor(cell.xMax / 16);
    int cellZMin = (int)floor(cell.zMin / 16);
    int cellZMax = (int)floor(cell.zMax / 16);

    for (int chunkX = cellXMin; chunkX <= cellXMax; chunkX++) {
        for (int chunkZ = cellZMin; chunkZ <= cellZMax; chunkZ++) {
            double chunkWorldXMin = chunkX * 16.0;
            double chunkWorldXMax = chunkWorldXMin + 16.0;
            double chunkWorldZMin = chunkZ * 16.0;
            double chunkWorldZMax = chunkWorldZMin + 16.0;

            if (chunkWorldXMax > cell.xMin && chunkWorldXMin < cell.xMax &&
                chunkWorldZMax > cell.zMin && chunkWorldZMin < cell.zMax) {
                double strongholdX = chunkX * 16.0 + 2.0;
                double strongholdZ = chunkZ * 16.0 + 2.0;

                double distanceToRay = calculateDistanceFromPointToRay(strongholdX, strongholdZ,
                    rayX, rayZ,
                    directionX, directionZ);

                double probability = calculateGaussianProbability(distanceToRay, standardDeviation);

                ChunkCandidate candidate;
                candidate.chunkX = chunkX;
                candidate.chunkZ = chunkZ;
                candidate.strongholdX = (int)strongholdX;
                candidate.strongholdZ = (int)strongholdZ;
                candidate.distanceFromRay = distanceToRay;
                candidate.probability = probability;

                chunkCandidates.push_back(candidate);
            }
        }
    }

    if (!chunkCandidates.empty()) {
        sort(chunkCandidates.begin(), chunkCandidates.end(),
            [](const ChunkCandidate& a, const ChunkCandidate& b) {
                return a.probability > b.probability;
            });
        return chunkCandidates[0];
    }

    ChunkCandidate fallback;
    fallback.chunkX = (int)floor(cell.centerX / 16);
    fallback.chunkZ = (int)floor(cell.centerZ / 16);
    fallback.strongholdX = fallback.chunkX * 16 + 2;
    fallback.strongholdZ = fallback.chunkZ * 16 + 2;
    fallback.distanceFromRay = 0.0;
    fallback.probability = 0.1;
    return fallback;
}

double StrongholdCalculator::calculateDistanceFromPointToRay(double pointX, double pointZ,
    double rayX, double rayZ,
    double directionX, double directionZ) {
    double vectorToPointX = pointX - rayX;
    double vectorToPointZ = pointZ - rayZ;

    double dotProduct = vectorToPointX * directionX + vectorToPointZ * directionZ;

    double projectionX = rayX + dotProduct * directionX;
    double projectionZ = rayZ + dotProduct * directionZ;

    double distanceX = pointX - projectionX;
    double distanceZ = pointZ - projectionZ;

    return sqrt(distanceX * distanceX + distanceZ * distanceZ);
}

double StrongholdCalculator::calculateGaussianProbability(double distance, double standardDeviation) {
    double exponent = -(distance * distance) / (2.0 * standardDeviation * standardDeviation);
    return exp(exponent);
}

void StrongholdCalculator::calculateStrongholdFromAngle(double playerX, double playerZ, double angle) {
    appState.strongholdCandidates.clear();

    double eyeStartX = playerX + 0.8;
    double eyeStartZ = playerZ + 0.8;

    double angleRad = angle * M_PI / 180.0;
    double dx = sin(angleRad);
    double dz = -cos(angleRad);

    vector<StrongholdCandidate> candidates;

    double singleEyeStdDev = 8.0;

    for (const auto& cell : strongholdCells) {
        double toCenterX = cell.centerX - eyeStartX;
        double toCenterZ = cell.centerZ - eyeStartZ;
        double t = (toCenterX * dx + toCenterZ * dz);

        if (t > 0) {
            double projectionX = eyeStartX + t * dx;
            double projectionZ = eyeStartZ + t * dz;

            if (projectionX >= cell.xMin && projectionX <= cell.xMax &&
                projectionZ >= cell.zMin && projectionZ <= cell.zMax) {
                ChunkCandidate bestChunk = findBestChunkInCell(cell, eyeStartX, eyeStartZ, dx, dz, singleEyeStdDev);

                StrongholdCandidate candidate;
                candidate.projectionX = bestChunk.strongholdX;
                candidate.projectionZ = bestChunk.strongholdZ;
                candidate.netherX = (int)round(bestChunk.strongholdX / 8.0);
                candidate.netherZ = (int)round(bestChunk.strongholdZ / 8.0);
                candidate.cellCenterX = cell.centerX;
                candidate.cellCenterZ = cell.centerZ;
                candidate.chunkX = bestChunk.chunkX;
                candidate.chunkZ = bestChunk.chunkZ;
                candidate.distance = sqrt(pow(bestChunk.strongholdX - playerX, 2) + pow(bestChunk.strongholdZ - playerZ, 2));
                candidate.distanceFromOrigin = (int)round(cell.distance);
                candidate.distanceRange = cell.distanceRange;
                candidate.rayDistance = bestChunk.distanceFromRay;

                double cellProbability = calculateProbability(candidate);
                candidate.probability = cellProbability * bestChunk.probability;
                candidate.isTriangulated = false;

                candidates.push_back(candidate);
            }
        }
    }

    if (!candidates.empty()) {
        sort(candidates.begin(), candidates.end(), [](const StrongholdCandidate& a, const StrongholdCandidate& b) {
            if (abs(a.probability - b.probability) < 0.001) {
                return a.distance < b.distance;
            }
            return a.probability > b.probability;
            });

        for (size_t i = 0; i < min((size_t)5, candidates.size()); i++) {
            appState.strongholdCandidates.push_back(candidates[i]);
        }

        appState.status = "Stronghold locations calculated with chunk precision";
        appState.showResults = true;
        appState.mode = MODE_RESULTS;
    }
    else {
        double fallbackDistance = 1500;
        double fallbackX = eyeStartX + dx * fallbackDistance;
        double fallbackZ = eyeStartZ + dz * fallbackDistance;

        StrongholdCandidate fallback;
        fallback.projectionX = (int)round(fallbackX);
        fallback.projectionZ = (int)round(fallbackZ);
        fallback.netherX = (int)round(fallbackX / 8.0);
        fallback.netherZ = (int)round(fallbackZ / 8.0);
        fallback.distance = fallbackDistance;
        fallback.distanceFromOrigin = (int)round(sqrt(fallbackX * fallbackX + fallbackZ * fallbackZ));
        fallback.probability = 0.5;
        fallback.isTriangulated = false;

        appState.strongholdCandidates.push_back(fallback);
        appState.status = "Approximate location (no exact cell match)";
        appState.showResults = true;
        appState.mode = MODE_RESULTS;
    }
}

void StrongholdCalculator::calculateStrongholdFromTriangulation(const ThrowData& throw1, const ThrowData& throw2) {
    appState.strongholdCandidates.clear();

    double x1 = throw1.position.x + 0.8;
    double z1 = throw1.position.z + 0.8;
    double angle1Rad = throw1.angle * M_PI / 180.0;
    double dx1 = sin(angle1Rad);
    double dz1 = -cos(angle1Rad);

    double x2 = throw2.position.x + 0.8;
    double z2 = throw2.position.z + 0.8;
    double angle2Rad = throw2.angle * M_PI / 180.0;
    double dx2 = sin(angle2Rad);
    double dz2 = -cos(angle2Rad);

    double intersectionX, intersectionZ;
    if (linesIntersect(x1, z1, dx1, dz1, x2, z2, dx2, dz2, intersectionX, intersectionZ)) {
        double triangulatedStdDev = 4.0;

        StrongholdCell* containingCell = nullptr;
        for (auto& cell : strongholdCells) {
            if (intersectionX >= cell.xMin && intersectionX <= cell.xMax &&
                intersectionZ >= cell.zMin && intersectionZ <= cell.zMax) {
                containingCell = &cell;
                break;
            }
        }

        if (containingCell != nullptr) {
            ChunkCandidate bestChunk = findBestChunkInCell(*containingCell,
                intersectionX, intersectionZ,
                0.0, 0.0,
                triangulatedStdDev);

            StrongholdCandidate triangulated;
            triangulated.projectionX = bestChunk.strongholdX;
            triangulated.projectionZ = bestChunk.strongholdZ;
            triangulated.netherX = (int)round(bestChunk.strongholdX / 8.0);
            triangulated.netherZ = (int)round(bestChunk.strongholdZ / 8.0);
            triangulated.chunkX = bestChunk.chunkX;
            triangulated.chunkZ = bestChunk.chunkZ;
            triangulated.distance = sqrt(pow(bestChunk.strongholdX - throw1.position.x, 2) +
                pow(bestChunk.strongholdZ - throw1.position.z, 2));
            triangulated.distanceFromOrigin = (int)round(sqrt(bestChunk.strongholdX * bestChunk.strongholdX +
                bestChunk.strongholdZ * bestChunk.strongholdZ));
            triangulated.probability = 0.95 * bestChunk.probability;
            triangulated.isTriangulated = true;
            triangulated.rayDistance = bestChunk.distanceFromRay;

            appState.strongholdCandidates.push_back(triangulated);
            appState.status = "Stronghold location found via triangulation with chunk precision";
        }
        else {
            StrongholdCandidate triangulated;
            triangulated.projectionX = (int)round(intersectionX);
            triangulated.projectionZ = (int)round(intersectionZ);
            triangulated.netherX = (int)round(intersectionX / 8.0);
            triangulated.netherZ = (int)round(intersectionZ / 8.0);
            triangulated.distance = sqrt(pow(intersectionX - throw1.position.x, 2) +
                pow(intersectionZ - throw1.position.z, 2));
            triangulated.distanceFromOrigin = (int)round(sqrt(intersectionX * intersectionX +
                intersectionZ * intersectionZ));
            triangulated.probability = 0.90;
            triangulated.isTriangulated = true;

            appState.strongholdCandidates.push_back(triangulated);
            appState.status = "Stronghold location found via triangulation (outside known cells)";
        }

        appState.showResults = true;
        appState.mode = MODE_RESULTS;
    }
    else {
        calculateStrongholdFromAngle(throw1.position.x, throw1.position.z, throw1.angle);
        appState.status = "Triangulation failed - using first throw only with chunk precision";
    }
}

double StrongholdCalculator::calculateProbability(const StrongholdCandidate& candidate) {
    double baseProbability = getDistanceProbability(candidate.distanceFromOrigin);

    int strongholdCountAtDistance = 0;
    for (const auto& cell : strongholdCells) {
        if (cell.distanceRange == candidate.distanceRange) {
            strongholdCountAtDistance++;
        }
    }

    if (strongholdCountAtDistance > 0) {
        return baseProbability / strongholdCountAtDistance;
    }

    return baseProbability;
}

double StrongholdCalculator::getDistanceProbability(int distanceFromOrigin) {
    int closestDistance = 500;
    double minDiff = abs(500 - distanceFromOrigin);

    for (const auto& pair : distanceProbabilities) {
        double diff = abs(pair.first - distanceFromOrigin);
        if (diff < minDiff) {
            minDiff = diff;
            closestDistance = pair.first;
        }
    }

    auto it = distanceProbabilities.find(closestDistance);
    if (it != distanceProbabilities.end()) {
        return it->second;
    }

    return 0.01;
}

bool StrongholdCalculator::linesIntersect(double x1, double z1, double dx1, double dz1,
    double x2, double z2, double dx2, double dz2,
    double& intersectionX, double& intersectionZ) {
    double denominator = dx1 * dz2 - dz1 * dx2;

    if (abs(denominator) < 1e-10) {
        return false;
    }

    double t1 = ((x2 - x1) * dz2 - (z2 - z1) * dx2) / denominator;

    intersectionX = x1 + t1 * dx1;
    intersectionZ = z1 + t1 * dz1;

    double t2 = ((x1 - x2) * dz1 - (z1 - z2) * dx1) / (-denominator);

    return t1 > 0 && t2 > 0;
}
