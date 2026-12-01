#include "PluginEditor.h"
juce::AudioProcessorEditor* DonatelloRackProcessor::createEditor() { return new DonatelloRackEditor (*this); }
