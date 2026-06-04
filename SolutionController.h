#ifndef HEATEQUATIONWITHDELAUNAYTRIANGULATION_SOLUTIONCONTROLLER_H
#define HEATEQUATIONWITHDELAUNAYTRIANGULATION_SOLUTIONCONTROLLER_H
#include "AnalyticalSolution/AnalyticalSolution.h"
#include "NumericSolution/NumericSolution.h"
#include "ReadWriteFiles/cereal_f.h"
#include "ReadWriteFiles/DataWriterForPlots.h"
#include <chrono>

class SolutionController {
public:
    SolutionController(int vertex_count, const DTO::PlateParams& plateParams, double dt, double experimentTime) : plate_params(plateParams) {
        auto t1 = std::chrono::steady_clock::now();

        NumericSolution numeric_solution(vertex_count, plateParams, dt);
        AnalyticalSolution analytical_solution(numeric_solution.getPoints(), numeric_solution.getFaces(), plateParams);

        std::cout << "Init time: " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count() << "s\n";

        int timeForWrite = std::ceil(1 / Constants::writePerSecond);
        long stepsPerWrite = std::ceil(timeForWrite / dt);

        std::vector<DTO::StepResultAndInfoForWrite> numStepsResults;
        std::vector<DTO::StepResultAndInfoForWrite> analyticalStepsResults;

        std::vector<double> writesTimes; //будем записывать в какое время проводили записи, по хорошему уже в отдельную структуру вынести надо
        std::vector<double> maxDiff; //будем считать max разницу между ЧИСЛЕННЫМ и аналитическим. т.е. численный-аналитический
        std::vector<double> avgQuadDiff; // Среднеквадратическая разница

        long steps = 0;
        int frames = 1;
        {
            DTO::HeatEquationStepResult zeroFrame = numeric_solution.getZeroFrame();
            numStepsResults.push_back(DTO::StepResultAndInfoForWrite(zeroFrame, 0, 0));
            analyticalStepsResults.push_back(DTO::StepResultAndInfoForWrite(zeroFrame, 0, 0));

            //тут же посчитаем в момент времени t=0
            writesTimes.push_back(0);
            maxDiff.push_back(getMaxDifference(zeroFrame.points, zeroFrame.points));
            avgQuadDiff.push_back(getRMSDifference(zeroFrame.points, zeroFrame.points));
        }

        t1 = std::chrono::steady_clock::now();
        std::cout << "all initialized successfully, start calc\n";
        while (numeric_solution.getCurrentTime() < experimentTime) {
            DTO::HeatEquationStepResult numStepResult = numeric_solution.step();
            if (steps % stepsPerWrite == 0) {
                DTO::HeatEquationStepResult analyticalStepResult = analytical_solution.stepOn(numeric_solution.getCurrentTime());
                numStepsResults.emplace_back(numStepResult, numeric_solution.getCurrentTime(), frames);
                analyticalStepsResults.emplace_back(analyticalStepResult, numeric_solution.getCurrentTime(), frames);

                writesTimes.push_back(numeric_solution.getCurrentTime());
                maxDiff.push_back(getMaxDifference(numStepResult.points, analyticalStepResult.points));
                avgQuadDiff.push_back(getRMSDifference(numStepResult.points, analyticalStepResult.points));
                frames++;
            }
            steps++;
        }

        std::cout << "Calculation time: " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count() << "s\n";

        double maxT = this->plate_params.tInit.plateT0, minT = this->plate_params.tInit.plateT0;
        {
            maxT = std::max(maxT, this->plate_params.tInit.bottomBoundaryT);
            maxT = std::max(maxT, this->plate_params.tInit.topBoundaryT);
            maxT = std::max(maxT, this->plate_params.tInit.leftBoundaryT);
            maxT = std::max(maxT, this->plate_params.tInit.rightBoundaryT);
            minT = std::min(minT, this->plate_params.tInit.bottomBoundaryT);
            minT = std::min(minT, this->plate_params.tInit.topBoundaryT);
            minT = std::min(minT, this->plate_params.tInit.leftBoundaryT);
            minT = std::min(minT, this->plate_params.tInit.rightBoundaryT);
        }

        DTO::AllDataResult allDataNumResult(plateParams.width, plateParams.height, maxT, minT, frames, experimentTime, dt, numStepsResults);
        // DTO::AllDataResult allDataAnalyticalResult(plateParams.width, plateParams.height, maxT, minT, frames, experimentTime, dt, analyticalStepsResults); //никуда не пишем, пусть пока будет, мб куда-то приделаю

        //запишем графики сначала
        DataWriter::writeTwoColumns(Constants::maxDiffPlotDataFile, writesTimes, maxDiff);
        DataWriter::writeTwoColumns(Constants::avgQuadDiffDataFile, writesTimes, avgQuadDiff);

        //пишем тепловые карты в бинарники
        cereal_f::writeToFile(allDataNumResult, Constants::numericResultFile);
        // cereal_f::writeToFile(allDataAnalyticalResult, "analytical_result.bin");
    }

private:

    double getMaxDifference(const std::vector<DTO::HeatPoint>& num, const std::vector<DTO::HeatPoint>& analytic) {
        double maxDiff = INT_MIN;
        for (int i = 0; i < num.size(); i++) {
            if (num[i].point.getX() > 0 && num[i].point.getY() > 0 && num[i].point.getX() < plate_params.width && num[i].point.getY() < plate_params.height && num[i].point == analytic[i].point) {
                maxDiff = std::max(maxDiff, num[i].temp - analytic[i].temp);
            }
        }

        return maxDiff;
    }

    double getRMSDifference(const std::vector<DTO::HeatPoint>& num, const std::vector<DTO::HeatPoint>& analytic) {
        double acc = 0;
        int steps = 0;
        for (int i = 0; i < num.size(); i++) {
            if (num[i].point.getX() > 0 && num[i].point.getY() > 0 && num[i].point.getX() < plate_params.width && num[i].point.getY() < plate_params.height && num[i].point == analytic[i].point) {
                acc += std::pow(num[i].temp - analytic[i].temp, 2);
                steps++;
            }
        }

        acc = acc / steps;
        return std::sqrt(acc);
    }
    DTO::PlateParams plate_params;
};


#endif //HEATEQUATIONWITHDELAUNAYTRIANGULATION_SOLUTIONCONTROLLER_H

// NUM avg step time: 0.000990623 s
// ANALYT step time: 0.0118762 s
//на 200 точках

// double totalTime = 0.0;

// auto t1 = std::chrono::steady_clock::now();
// auto t2 = std::chrono::steady_clock::now();
// totalTime += std::chrono::duration<double>(t2 - t1).count();
// ++steps;
// double avgTime = totalTime / steps;
// std::cout << "avg step time: " << avgTime << " s\n";