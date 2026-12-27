#include "ForecastModel.h"

#include <limits>

CForecastModel::CForecastModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

void CForecastModel::SetRows(const QList<SRow>& aRows)
{
    if (aRows == m_aRows)
    {
        return;
    }
    beginResetModel();
    m_aRows = aRows;
    endResetModel();
}

int CForecastModel::rowCount(const QModelIndex& oParent) const
{
    return oParent.isValid() ? 0 : static_cast<int>(m_aRows.size());
}

QVariant CForecastModel::data(const QModelIndex& oIndex, int nRole) const
{
    if (!oIndex.isValid() || oIndex.row() >= m_aRows.size())
    {
        return QVariant();
    }
    const SRow& oRow = m_aRows.at(oIndex.row());

    switch (nRole)
    {
    case eHourRole:          return oRow.nHour;
    case eWeatherCodeRole:   return oRow.nWeatherCode.value_or(-1);
    case eIsDayRole:         return oRow.bIsDay;
    case eTemperatureRole:   return oRow.fTemperatureC.value_or(std::numeric_limits<double>::quiet_NaN());
    case ePrecipitationRole: return oRow.nPrecipitationProbability.value_or(-1);
    default:                 return QVariant();
    }
}

QHash<int, QByteArray> CForecastModel::roleNames() const
{
    return {
        { eHourRole, "hour" },
        { eWeatherCodeRole, "weatherCode" },
        { eIsDayRole, "isDay" },
        { eTemperatureRole, "temperature" },
        { ePrecipitationRole, "precipitation" },
    };
}
