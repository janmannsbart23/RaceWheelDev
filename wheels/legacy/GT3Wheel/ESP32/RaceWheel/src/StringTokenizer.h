/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
  StringTokenizer.h - Library for spliting strings into tokens using delimiters.
  Created by Ujjwal Syal, February 22, 2016.
  Released into the public domain.
*/
#ifndef StringTokenizer_h
#define StringTokenizer_h

#include "Arduino.h"

class StringTokenizer
{
public:
  StringTokenizer(String str, String del);
  boolean hasNext();
  String nextToken();

private:
  String _str;
  String _del;
  int ptr;
};

#endif