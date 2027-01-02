/************************************************************************
 **
 **  @file   tst_vevolution.h
 **  @author Valentina project
 **  @date   2 1, 2027
 **
 **  @brief
 **  @copyright
 **  This source code is part of the Valentina project, a pattern making
 **  program, whose allow create and modeling patterns of clothing.
 **  Copyright (C) 2027 Valentina project
 **  <https://gitlab.com/smart-pattern/valentina> All Rights Reserved.
 **
 **  Valentina is free software: you can redistribute it and/or modify
 **  it under the terms of the GNU General Public License as published by
 **  the Free Software Foundation, either version 3 of the License, or
 **  (at your option) any later version.
 **
 **  Valentina is distributed in the hope that it will be useful,
 **  but WITHOUT ANY WARRANTY; without even the implied warranty of
 **  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 **  GNU General Public License for more details.
 **
 **  You should have received a copy of the GNU General Public License
 **  along with Valentina.  If not, see <http://www.gnu.org/licenses/>.
 **
 *************************************************************************/

#ifndef TST_VEVOLUTION_H
#define TST_VEVOLUTION_H

#include <QObject>

class TST_VEvolution : public QObject
{
    Q_OBJECT // NOLINT

public:
    explicit TST_VEvolution(QObject *parent = nullptr);

private slots:
    void ReadsFile_data() const;
    void ReadsFile() const;
    void DescriptionRoundTrip() const;
    void RuleFormulaSelectsTheSize() const;
    void RuleValuesRoundTrip() const;
    void JumpsRoundTrip() const;
    void InsertedValueFollowsTheRange() const;
    void TransformTurnsAndMirrors() const;
};

#endif // TST_VEVOLUTION_H
