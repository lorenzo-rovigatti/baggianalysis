/*
 * Trajectory.cpp
 */

#include <baggianalysis/io/Trajectory.h>

#include <spdlog/fmt/fmt.h>

namespace ba {

Trajectory::Trajectory(std::shared_ptr<Reader> reader) :
				_reader(reader) {
	if(_reader == nullptr) {
		throw std::invalid_argument("A trajectory needs a reader");
	}
}

std::shared_ptr<Frame> Trajectory::_read(std::size_t i) {
	auto frame = _reader->read_frame(i);
	for(const auto &transform : _transforms) {
		frame = transform(frame);
		if(frame == nullptr) {
			throw std::runtime_error(fmt::format("A transform returned no frame (frame {})", i));
		}
	}
	return frame;
}

std::shared_ptr<Frame> Trajectory::frame(std::size_t i) {
	if(i >= size()) {
		throw std::out_of_range(fmt::format("Frame index {} is out of range (the trajectory contains {} frames)", i, size()));
	}
	if(_loaded) {
		return _cache[i];
	}
	return _read(i);
}

void Trajectory::add_transform(Transform transform) {
	if(!transform) {
		throw std::invalid_argument("The transform cannot be empty");
	}
	_transforms.push_back(transform);
	unload();
}

void Trajectory::load() {
	std::vector<std::shared_ptr<Frame>> frames;
	frames.reserve(size());
	for(std::size_t i = 0; i < size(); i++) {
		frames.push_back(_read(i));
	}
	_cache = std::move(frames);
	_loaded = true;
}

void Trajectory::unload() {
	_cache.clear();
	_cache.shrink_to_fit();
	_loaded = false;
}

} /* namespace ba */
