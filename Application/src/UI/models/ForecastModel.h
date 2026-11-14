#pragma once

#include <QAbstractListModel>
#include <QList>

#include <optional>

/*!
    \brief The forecast strip's columns: the next ~12 hours in 2-hour steps.

    CMirrorAdapter picks the hours from MirrorState's hourly forecast; this
    class only holds them. It resets when the columns change, which happens
    once an hour or on a new forecast -- nothing here is animated row by row.

    Roles: hour (0-23, local), weatherCode (-1: none), isDay,
    temperature (NaN: none), precipitation (-1: none). See ForecastStrip.qml.
 */
class CForecastModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    enum ERole
    {
        eHourRole = Qt::UserRole + 1,
        eWeatherCodeRole,
        eIsDayRole,
        eTemperatureRole,
        ePrecipitationRole
    };

    struct SRow
    {
        int nHour = 0;
        std::optional<int> nWeatherCode;
        bool bIsDay = true;
        std::optional<double> fTemperatureC;
        std::optional<int> nPrecipitationProbability;

        bool operator==(const SRow&) const = default;
    };

public:
    explicit CForecastModel(QObject* parent = nullptr);

    //! Resets the model if lRows differs from what it shows.
    void SetRows(const QList<SRow>& lRows);

    // QAbstractListModel
    int rowCount(const QModelIndex& oParent = QModelIndex()) const override;
    QVariant data(const QModelIndex& oIndex, int nRole) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QList<SRow> m_lRows;
};
