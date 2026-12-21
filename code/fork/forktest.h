/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/


#pragma once


/*
 * Scripted orders for testing fork modules in a map capture. A map's [ForkTest] section lists
 * entries of the form "label=frame,order,arguments"; each runs before the logic frame it names.
 * Objects are named TYPE:n, the nth object of that type in the order the game keeps them.
 * Orders: log,interval  move,unit,x,y  attack,unit,target  mission,unit,name  stop,unit  hitch,unit,trailer  deploy,unit  turn,unit,dir  kill,object
 * tote,carryall,unit  click,unit,object (as a player's click; no object = the unit itself)
 * action,unit,object  exit,factory,unittype  complete,yard (as a building finishing)  build,yard,type,x,y (as a
 * placed building)  redeploy (lets construction yards pack up)  save,file  load,file.
 * Results go to the debug log as lines that start with FTEST.
 */
void Fork_Test_Frame(int frame);
